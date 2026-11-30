// Exercise the roster the game actually installed with independently seeded historical rows.
#pragma once

struct ProgressiveGpRoster {
    std::vector<uint8_t> weekend, session, drivers;

    void publish(int round, const std::vector<Pc1Row> &grid)
    {
        const auto &fixture = ::fake::calendar_weekends[static_cast<size_t>(round - 1)];
        weekend.assign(fixture.begin(), fixture.end());
        session.assign(0xa0, 0);

        // The game stores the GP's participant list separately from live career entrants.
        auto live = std::move(::fake::rows);
        ::fake::rows.clear();
        for (const auto &row : grid)
            if (row.seat.seat >= 0 && row.seat.seat <= 1)
                ::fake::add_row(row.seat.driver, row.seat.team, row.seat.seat, row.seat.human, row.look);
        drivers = std::move(::fake::rows);
        ::fake::rows = std::move(live);
        ::fake::publish();

        ::fake::put32(session, 0x08, 15);
        ::fake::putp(session, 0x20, drivers.data());
        ::fake::putp(session, 0x28, drivers.data() + drivers.size());
        ::fake::putp(weekend, 0x220, session.data());
        ::fake::putp(weekend, 0x228, session.data() + session.size());
        ::fake::putp(::fake::weekends, static_cast<size_t>(round - 1) * sizeof(uintptr_t), weekend.data());
    }

    void completed()
    {
        ::fake::put32(weekend, 0x23c, 1);
        ::fake::put32(session, 0x10, 1);
    }
};

void progressive_observed_transfers(::fake::Game &g, const json::Value &baseline)
{
    begin("Progressive lifecycle: known live transfers survive race accounting, reload and a scheduled change");
    Career c(g, baseline, "f1_career_2026", "driver_career_sw_progressive:6060606060606060", "lewis_hamilton");
    c.group = kRealGroup;
    c.reported_year = 2017;
    Pc1History history(c);
    const auto opening = history.historical;
    std::vector<size_t> ai_seats;
    std::set<uint32_t> teams;
    for (size_t i = 0; i < opening.size(); ++i)
        if (!opening[i].seat.human && teams.insert(opening[i].seat.team).second)
            ai_seats.push_back(i);
    const auto newcomer = std::find_if(history.initial.begin(), history.initial.end(), [&](const Pc1Row &candidate) {
        return !candidate.seat.human && std::none_of(opening.begin(), opening.end(), [&](const Pc1Row &seated) {
            return seated.driver == candidate.driver || seated.seat.driver == candidate.seat.driver;
        });
    });
    if (ai_seats.size() < 4 || newcomer == history.initial.end()) {
        check(false, "the fixture supplies four teams and one known driver outside the opening grid");
        end();
        return;
    }
    const size_t replacement = ai_seats[0], left = ai_seats[1], right = ai_seats[2], scheduled = ai_seats[3];
    const auto outgoing = opening[replacement];
    const auto scheduled_out = opening[scheduled];
    const auto replacement_team = c.team_of_stat(outgoing.seat.team);
    const auto old_team = c.team_of_stat(opening[left].seat.team);
    const auto new_team = c.team_of_stat(opening[right].seat.team);
    auto use_seat = [](Pc1Row driver, const Career::Seat &seat) {
        driver.seat.team = seat.team;
        driver.seat.seat = seat.seat;
        return driver;
    };
    Pc1Row incoming = *newcomer;
    incoming.look = 16001;
    Pc1History::add_look(2017, incoming, incoming.look);
    Pc1Row scheduled_in = scheduled_out;
    scheduled_in.driver = "pc2_scheduled_returnee";
    scheduled_in.seat.driver = 2600;
    scheduled_in.look = 16002;
    Pc1History::add_look(2017, scheduled_in, scheduled_in.look);
    g_real["pool"].if_array()->push_back(json::Value::object({
        {"driver", scheduled_in.driver}, {"stat_id", static_cast<int>(scheduled_in.seat.driver)}}));
    g_real["seasons"]["2017"]["changes"] = json::Array{json::Value::object({
        {"round", 4}, {"real_round_count", 20}, {"slot", history.slot_of.at(scheduled_out.seat.team)},
        {"seat", scheduled_out.seat.seat}, {"out", scheduled_out.driver}, {"in", scheduled_in.driver},
        {"kind", "replace"}, {"track", 3}, {"look", json::Value::object({{"stat_id", scheduled_in.look}})}})};

    std::vector<uint8_t> tracks(20);
    for (size_t i = 0; i < tracks.size(); ++i)
        tracks[i] = static_cast<uint8_t>(i);
    ::fake::set_calendar(tracks);
    g.rounds = static_cast<int>(tracks.size());
    const auto human = std::find_if(opening.begin(), opening.end(), [](const Pc1Row &row) { return row.seat.human; });
    if (human == opening.end()) {
        check(false, "the fixture supplies a player for the core to corroborate");
        end();
        return;
    }
    ::fake::career_state.has_player = 1;
    ::fake::career_state.player_driver = human->seat.driver << 16;
    ::fake::career_state.player_team = human->seat.team << 16;
    std::vector<ProgressiveGpRoster> evidence(tracks.size());
    auto publish_gp_grid = [&](int round, const std::vector<Pc1Row> &grid) {
        evidence[static_cast<size_t>(round - 1)].publish(round, grid);
    };
    publish_gp_grid(1, opening);
    Pc1History::publish(opening);
    c.load();
    c.enter_hub();
    g.frames(2.5);
    check(market_active() && g_ov.round == 0 && g_state.year == 2017,
          "the complete opening lineup establishes the verified historical career");
    const auto path = storage_path(c.id), key = c.id + "|" + kAddon;
    if (!g.files.count(path) || !g.career_data.count(key)) {
        c.unload();
        end();
        return;
    }
    const auto seat_actions = g.seat_log.size();
    auto classify = [&] {
        auto &gp = evidence[static_cast<size_t>(g.round - 1)];
        gp.completed();
        std::vector<uint32_t> starters;
        for (const auto &seat : c.seats())
            if (seat.seat >= 0 && seat.seat <= 1)
                starters.push_back(seat.driver);
        std::shuffle(starters.begin(), starters.end(), c.rng);
        ::fake::add_round(starters);
        ::fake::publish_standings();
        ++g.round;
        ::fake::put32(::fake::sessions.back(), 0x20, 15);
        ::fake::put32(::fake::season, 0x2a0, static_cast<uint32_t>(g.round - 1));
    };
    auto advance = [&] {
        classify();
        visit(c, g);
    };
    advance();
    const auto race_one = g.files.at(path);
    const auto core_race_one = g.career_data.at(key);
    const int writes = g.data_sets;
    const auto news_cursor = g_state.next_news_id;

    auto moved = opening;
    moved[replacement] = use_seat(incoming, outgoing.seat);
    moved[left] = use_seat(opening[right], opening[left].seat);
    moved[right] = use_seat(opening[left], opening[right].seat);
    auto reserve = outgoing;
    reserve.seat.seat = -1;
    moved.push_back(reserve);

    auto require_hold = [&](const std::vector<Pc1Row> &grid, const char *reason) {
        Pc1History::publish(grid);
        visit(c, g);
        c.game_save();
        check(!market_active() && g_ov.waiting_year && g_state.round == 1 &&
                  g.files.at(path) == race_one && g.career_data.at(key) == core_race_one && g.data_sets == writes &&
                  g_state.next_news_id == news_cursor,
              reason);
    };
    auto duplicate = moved;
    duplicate[left] = use_seat(moved[right], duplicate[left].seat);
    require_hold(duplicate, "a duplicated racing driver is held with both market copies preserved");
    auto incomplete = moved;
    incomplete.pop_back();
    incomplete.pop_back();
    require_hold(incomplete, "an incomplete live lineup cannot advance or write the market");
    require_hold(history.initial, "the temporary stock lineup cannot replace a verified historical grid");
    auto mixed = moved;
    mixed[replacement].look = newcomer->look;
    require_hold(mixed, "a 20-car mixed-era lineup cannot take over the historical market");
    require_hold(mixed, "a second HQ observation still rejects the mixed-era lineup");

    auto occupants = [&](std::string_view team, int seat, std::string_view driver) {
        const auto *t = g_state.team(team);
        return t && t->seats[static_cast<size_t>(seat)] == driver;
    };
    auto transferred = [&] {
        return occupants(replacement_team, outgoing.seat.seat, incoming.driver) &&
               occupants(old_team, opening[left].seat.seat, opening[right].driver) &&
               occupants(new_team, opening[right].seat.seat, opening[left].driver);
    };
    auto results = [&](std::string_view id, const std::vector<std::string> &expected, int starts = -1) {
        const auto *driver = g_state.driver(id);
        if (starts < 0)
            starts = static_cast<int>(std::count_if(expected.begin(), expected.end(),
                        [](const std::string &team) { return !team.empty(); }));
        return driver && driver->starts == starts && driver->race_team == expected;
    };
    auto lineup_news = [&](std::string_view driver, std::string_view team, int round) {
        return std::count_if(g_state.news.begin(), g_state.news.end(), [&](const ss::NewsItem &story) {
            return story.kind == "lineup" && story.official && story.round == round &&
                   story.driver == driver && story.to == team;
        });
    };
    require_hold(moved, "a changed live roster needs independent GP participant evidence");
    g.frames(10);
    check(!market_active() && g.data_sets == writes,
          "frame retries alone cannot corroborate an unscheduled roster");
    publish_gp_grid(2, opening);
    require_hold(moved, "a complete GP field listing the old drivers cannot corroborate the changed roster");
    publish_gp_grid(2, incomplete);
    require_hold(moved, "an incomplete GP field cannot corroborate the changed roster");
    publish_gp_grid(2, moved);
    visit(c, g);
    check(market_active() && transferred() && g_state.year == 2017 && g_ov.round == 1,
          "the historical market follows a known replacement and a two-team swap");
    check(lineup_news(incoming.driver, replacement_team, 2) == 1 &&
              lineup_news(opening[left].driver, new_team, 2) == 1 &&
              lineup_news(opening[right].driver, old_team, 2) == 1,
          "the news records each confirmed incoming driver and team exactly once");
    publish_gp_grid(3, moved);
    advance();
    check(market_active() && g_ov.round == 2 && results(outgoing.driver, {replacement_team}) &&
              results(incoming.driver, {"", replacement_team}) && results(opening[left].driver, {old_team, new_team}),
          "both GPs credit the actual drivers and constructors for the two different lineups");
    c.game_save();
    const auto confirmed_news = g_state.next_news_id;
    c.unload();
    c.load();
    c.enter_hub();
    g.frames(2.5);
    check(market_active() && transferred() && g_ov.round == 2 &&
              results(outgoing.driver, {replacement_team}) && results(incoming.driver, {"", replacement_team}) &&
              g_state.next_news_id == confirmed_news,
          "the same unscheduled roster and both GP classifications survive a reload");

    classify();
    g.round = 3; // HQ still shows the finished GP while the provider has prepared round four.
    ::fake::put32(::fake::season, 0x2a0, 2);
    moved[scheduled] = scheduled_in;
    reserve = scheduled_out;
    reserve.seat.seat = -1;
    moved.push_back(reserve);
    publish_gp_grid(4, moved);
    Pc1History::publish(moved);
    visit(c, g);
    check(market_active() && g_ov.round == 3 && transferred() &&
              occupants(c.team_of_stat(scheduled_in.seat.team), scheduled_in.seat.seat, scheduled_in.driver),
          "the scheduled replacement is applied on its own seat without undoing the observed transfers");
    const auto scheduled_team = c.team_of_stat(scheduled_out.seat.team);
    check(results(incoming.driver, {"", replacement_team, replacement_team}) &&
              results(scheduled_out.driver, {scheduled_team, scheduled_team, scheduled_team}) &&
              g_state.deals.empty() &&
              g.seat_log.size() == seat_actions,
          "the provider's grid changes preserve results without creating market deals or writing game seats");
    check(lineup_news(scheduled_in.driver, scheduled_team, 4) == 1 &&
              lineup_news(incoming.driver, replacement_team, 2) == 1,
          "the scheduled seat has one new story and preserves the earlier observed changes");
    g.round = 4;
    ::fake::put32(::fake::season, 0x2a0, 3);
    visit(c, g);
    check(market_active() && g_ov.round == 3 && transferred() &&
              results(incoming.driver, {"", replacement_team, replacement_team}),
          "moving HQ to the prepared round keeps the verified roster and does not recount the previous GP");
    c.unload();

    // An existing game career can load Silly Season for the first time with a non-catalogue roster.
    std::map<uint32_t, uint32_t> era_cars;
    for (auto &team : *g_real["seasons"]["2017"]["teams"].if_array()) {
        const int slot = static_cast<int>(team["slot"].as_int());
        const auto team_stat = std::find_if(history.slot_of.begin(), history.slot_of.end(), [&](const auto &entry) {
            return entry.second == slot;
        });
        if (team_stat == history.slot_of.end())
            continue;
        const auto car = static_cast<uint32_t>(18000 + slot);
        era_cars[team_stat->first] = car;
        team["vehicle"] = json::Value::object({{"stat_id", static_cast<int>(car)}});
    }
    auto apply_era_cars = [&](std::vector<uint8_t> &entries, bool wrong_vehicle) {
        for (size_t offset = 0; offset + rows::kSize <= entries.size(); offset += rows::kSize) {
            const auto team = rows::at<uint32_t>(entries, offset + rows::kTeam) >> 16;
            if (!rows::at<uint16_t>(entries, offset + rows::kPosition) || !era_cars.count(team))
                continue;
            const uint32_t car = era_cars.at(team) + (wrong_vehicle && offset == 0 ? 500 : 0);
            ::fake::put32(entries, offset + rows::kVehicle, car << 16);
        }
    };
    c.id = "driver_career_sw_progressive:6161616161616161";
    ::fake::records.clear();
    ::fake::sessions.clear();
    ::fake::publish_standings();
    auto publish_bootstrap_grid = [&](bool wrong_vehicle) {
        Pc1History::publish(moved);
        publish_gp_grid(4, moved);
        apply_era_cars(::fake::rows, wrong_vehicle);
        apply_era_cars(evidence[3].drivers, wrong_vehicle);
    };
    publish_bootstrap_grid(true);
    c.load();
    c.enter_hub();
    g.frames(2.5);
    check(!market_active() && !pc1_has_save(g, c.id),
          "a cold historical load with no prior anchor rejects a conflicting vehicle era despite the matching GP field");
    publish_bootstrap_grid(false);
    visit(c, g);
    check(market_active() && transferred() && g_state.round == 3 && g_state.results_read == 0 &&
              player_starts() == 0 && pc1_has_save(g, c.id),
          "matching era vehicles and a full race grid open the mid-season career without fabricating past classifications");
    c.unload();

    c.id = "driver_career_sw_progressive:6262626262626262";
    auto before_scheduled = moved;
    before_scheduled[scheduled] = scheduled_out;
    before_scheduled.pop_back(); // the outgoing driver still raced those three GPs
    for (int round = 1; round <= 3; ++round) {
        const auto &grid = round == 1 ? opening : before_scheduled;
        publish_gp_grid(round, grid);
        auto &gp = evidence[static_cast<size_t>(round - 1)];
        gp.completed();
        apply_era_cars(gp.drivers, false);
        if (round == 3) {
            ::fake::putp(gp.session, 0x20, nullptr);
            ::fake::putp(gp.session, 0x28, nullptr);
        }
        std::vector<uint32_t> classified;
        for (const auto &row : grid)
            if (row.seat.seat >= 0 && row.seat.seat <= 1)
                classified.push_back(row.seat.driver);
        ::fake::add_round(classified);
        ::fake::put32(::fake::sessions.back(), 0x20, 15);
    }
    ::fake::publish_standings();
    publish_bootstrap_grid(false);
    c.load();
    c.enter_hub();
    g.frames(2.5);
    const auto *former = g_state.driver(scheduled_out.driver);
    auto history_detail = [](std::string_view id) {
        const auto *d = g_state.driver(id);
        std::string text{id};
        if (!d) return text + " missing";
        text += " " + std::to_string(d->starts) + " starts";
        for (size_t i = 0; i < d->race_team.size(); ++i)
            text += " [" + d->race_team[i] + "]";
        return text;
    };
    check(market_active() && g_state.round == 3 && g_state.results_read == 3 &&
              results(outgoing.driver, {replacement_team}) && results(opening[left].driver, {old_team, new_team, ""}, 3) &&
              former && former->starts == 3 && former->race_pos.size() >= 3 && former->race_pos[2] > 0 &&
              former->race_team == std::vector<std::string>{scheduled_team, scheduled_team, ""},
          "a cold load backfills actual results for former racers and leaves the constructor unknown when race evidence is missing (" +
              history_detail(outgoing.driver) + ", " + history_detail(opening[left].driver) + ", " +
              history_detail(scheduled_out.driver) + ")");
    c.unload();
    end();
}

void progressive_addon_transfers(::fake::Game &g, const json::Value &baseline)
{
    begin("Progressive lifecycle: Chaos replacements require an eligible verified grid and game confirmation");
    enum class Trial { disabled, provisional, waiting, protected_seats, refused, ignored, accepted };
    const std::string old_intensity{std::string_view(intensity)};
    const std::string old_rumours{std::string_view(rumours)};
    const ss::Settings old_settings = settings();
    g.pick("intensity", "caos");
    g.pick("rumours", "off");
    g.toggle("protect_teammate", true);
    g.toggle("living_market", false);
    g.toggle("team_plans", false);
    int sequence = 0;
    for (Trial trial : {Trial::disabled, Trial::provisional, Trial::waiting, Trial::protected_seats,
                        Trial::refused, Trial::ignored, Trial::accepted}) {
        g.toggle("midseason", false);
        Career c(g, baseline, "f1_career_2026", trial == Trial::provisional ? "f1_career_sw_progressive.driver_career:new1"
                 : "driver_career_sw_progressive:707070707070707" + std::to_string(++sequence), "lewis_hamilton");
        c.group = kRealGroup;
        c.reported_year = 2017;
        Pc1History history(c);
        const auto &rows = history.historical;
        const auto human = std::find_if(rows.begin(), rows.end(), [](const auto &row) { return row.seat.human; });
        if (human == rows.end()) {
            check(false, "the transfer fixture has an independently identified human entrant");
            break;
        }
        ::fake::career_state.player_driver = human->seat.driver << 16;
        ::fake::career_state.player_team = human->seat.team << 16;
        std::vector<const Pc1Row *> candidates;
        const Pc1Row *teammate = nullptr;
        for (const auto &row : rows)
            if (row.seat.team != human->seat.team)
                candidates.push_back(&row);
            else if (!row.seat.human)
                teammate = &row;
        if (candidates.size() < 3 || !teammate) {
            check(false, "the transfer fixture has an AI target, a separate protected seat and a teammate");
            break;
        }
        const Pc1Row &target = *candidates[0], &scheduled = *candidates[2];
        const std::string target_team = c.team_of_stat(target.seat.team);
        const std::string scheduled_team = c.team_of_stat(scheduled.seat.team);
        const std::string human_team = c.team_of_stat(human->seat.team);
        constexpr uint32_t free_stat = 2700, planned_stat = 2701;
        constexpr int free_look = 17000, planned_look = 17001;
        const std::string free_driver = "pc2_transfer_candidate", planned = "pc2_planned_driver";
        auto register_free = [&](const std::string &id, uint32_t stat, int look) {
            Pc1History::add_look(2017, Pc1Row{{stat, 0, -1, false}, id, look}, look);
            g_real["pool"].if_array()->push_back(json::Value::object({
                {"driver", id}, {"stat_id", static_cast<int>(stat)},
                {"default_look", json::Value::object({{"stat_id", look}})}}));
            ::fake::add_row(stat, -1, -1, false, look);
        };
        Pc1History::publish(rows);
        register_free(free_driver, free_stat, free_look);
        register_free(planned, planned_stat, planned_look);
        ::fake::publish();
        g_real["seasons"]["2017"]["changes"] = json::Array{json::Value::object({
            {"round", 10}, {"real_round_count", 20}, {"track", 9},
            {"slot", history.slot_of.at(scheduled.seat.team)}, {"seat", scheduled.seat.seat},
            {"kind", "replace"}, {"out", scheduled.driver}, {"in", planned},
            {"look", json::Value::object({{"stat_id", planned_look}})}})};
        std::vector<uint8_t> tracks(20);
        for (size_t i = 0; i < tracks.size(); ++i)
            tracks[i] = static_cast<uint8_t>(i);
        ::fake::set_calendar(tracks);
        g.rounds = static_cast<int>(tracks.size());
        std::vector<ProgressiveGpRoster> race_grid(6);
        for (int round = 1; round <= 6; ++round)
            race_grid[static_cast<size_t>(round - 1)].publish(round, rows);
        if (trial == Trial::provisional)
            c.create();
        else
            c.load();
        c.enter_hub();
        g.frames(2.5);
        for (int round = 1; round <= 5; ++round) {
            race_grid[static_cast<size_t>(round - 1)].completed();
            c.finish_race();
            ::fake::put32(::fake::sessions.back(), 0x20, 15);
            ::fake::put32(::fake::season, 0x2a0, static_cast<uint32_t>(g.round - 1));
            visit(c, g);
        }

        if (!market_active() || g_state.round != 5 || !g_state.driver(free_driver) || !g_state.driver(planned) ||
            !g_state.driver(target.driver) || !g_state.driver(scheduled.driver) || !g_state.driver(teammate->driver)) {
            check(false, "the fifth GP is counted and all eligible and protected drivers exist");
            c.unload();
            break;
        }
        for (auto &[id, driver] : g_state.drivers)
            driver.form = 1;
        for (const auto &team : {target_team, scheduled_team, human_team})
            g_state.team(team)->patience = 0;
        g_state.driver(scheduled.driver)->form = -8;
        g_state.driver(teammate->driver)->form = -8;
        g_state.driver(planned)->form = 10;
        g_state.team(target_team)->reserve = free_driver;
        g_state.driver(free_driver)->reserve_of = target_team;
        if (trial != Trial::protected_seats)
            g_state.driver(target.driver)->form = -8;

        ss::HistoricalSeatProtection protection;
        protection.seats.emplace(scheduled_team, scheduled.seat.seat);
        protection.drivers.insert(scheduled.driver);
        protection.drivers.insert(planned);
        ss::Settings chaos = settings();
        chaos.midseason = true;
        bool eligible = false;
        for (uint64_t seed = 1; seed <= 100 && !eligible; ++seed) {
            ss::State probe = g_state;
            probe.rng = seed;
            const auto proposal = ss::propose_historical_replacement(probe, chaos, protection);
            if (proposal && proposal->change.team == target_team && proposal->change.driver == free_driver) {
                g_state.rng = seed;
                eligible = true;
            }
        }
        if (trial == Trial::protected_seats)
            check(!eligible, "the pure Chaos decision protects the player's teammate and the scheduled seat");
        else
            check(eligible, "a deterministic Chaos decision selects the eligible racer and free replacement");
        if (trial == Trial::accepted) {
            std::array<int, 3> picks{};
            const std::array modes{ss::Intensity::realistic, ss::Intensity::lively, ss::Intensity::chaos};
            bool caps = true;
            for (size_t i = 0; i < modes.size(); ++i) {
                auto options = chaos;
                options.intensity = modes[i];
                const int limit = 2 + static_cast<int>(i);
                uint64_t winning_seed = 0;
                for (uint64_t seed = 1; seed <= 128; ++seed) {
                    ss::State probe = g_state;
                    probe.rng = seed;
                    if (ss::propose_historical_replacement(probe, options, protection)) {
                        ++picks[i];
                        winning_seed = seed;
                    }
                }
                ss::State at_cap = g_state, below_cap = g_state;
                at_cap.rng = below_cap.rng = winning_seed;
                at_cap.midseason_moves = limit;
                below_cap.midseason_moves = limit - 1;
                caps &= winning_seed && !ss::propose_historical_replacement(at_cap, options, protection) &&
                        bool(ss::propose_historical_replacement(below_cap, options, protection));
            }
            check(picks[0] > 0 && picks[0] < picks[1] && picks[1] < picks[2] && caps,
                  "the same 128 seeds give more historical moves at higher intensities with caps of two, three and four (" +
                      std::to_string(picks[0]) + ", " + std::to_string(picks[1]) + ", " + std::to_string(picks[2]) + ")");
        }

        if (trial != Trial::disabled)
            g.toggle("midseason", true);
        g.refuse_all = trial == Trial::refused;
        g.seats_ignored = trial == Trial::ignored;
        g.seats_follow_driver_look = trial == Trial::accepted;
        if (trial == Trial::waiting) {
            auto partial = rows;
            partial.pop_back();
            Pc1History::publish(partial);
        }
        visit(c, g);
        const bool attempted = trial == Trial::refused || trial == Trial::ignored || trial == Trial::accepted;
        const auto writes = g.seat_log.size();
        check((attempted && writes == 1) || (!attempted && writes == 0),
              "the SDK sees one eligible stable attempt and zero writes with the setting off, pending, temporary or protected");
        const auto story = [&](std::string_view id, std::string_view team) {
            return std::count_if(g_state.news.begin(), g_state.news.end(), [&](const ss::NewsItem &item) {
                return item.kind == "lineup" && item.official && item.driver == id && item.to == team;
            });
        };
        const bool accepted = trial == Trial::accepted;
        check(story(free_driver, target_team) == (accepted ? 1 : 0) &&
                  g_state.team(target_team)->seats[static_cast<size_t>(target.seat.seat)] ==
                      (accepted ? free_driver : target.driver) &&
                  g_state.team(scheduled_team)->seats[static_cast<size_t>(scheduled.seat.seat)] == scheduled.driver &&
                  g_state.team(human_team)->seats[static_cast<size_t>(teammate->seat.seat)] == teammate->driver,
              "only the read-back-confirmed incoming driver changes the market or creates a story");
        if (accepted) {
            const auto *incoming = g_state.driver(free_driver), *outgoing = g_state.driver(target.driver);
            check(incoming && incoming->contract == 2017 && g_state.team(target_team)->reserve != free_driver &&
                      outgoing && outgoing->contract == 0 && outgoing->released,
                  "the confirmed signing clears the previous contract and the incoming driver's old reserve slot");
        }
        if (attempted) {
            if (accepted) {
                auto confirmed = rows;
                const size_t slot = static_cast<size_t>(&target - rows.data());
                confirmed[slot].seat.driver = free_stat;
                confirmed[slot].driver = free_driver;
                confirmed[slot].look = free_look;
                race_grid.back().publish(6, confirmed);
            }
            c.game_save();
            c.unload();
            c.load();
            c.enter_hub();
            g.frames(2.5);
            check(market_active() && g.seat_log.size() == writes && story(free_driver, target_team) == (accepted ? 1 : 0),
                  "reloading cannot issue or announce a second attempt for the same completed GP");
            if (accepted) {
                g.toggle("midseason", false);
                race_grid.back().completed();
                c.finish_race();
                ::fake::put32(::fake::sessions.back(), 0x20, 15);
                ::fake::put32(::fake::season, 0x2a0, static_cast<uint32_t>(g.round - 1));
                visit(c, g);
                const auto *incoming = g_state.driver(free_driver), *outgoing = g_state.driver(target.driver);
                check(market_active() && g_state.round == 6 && incoming && incoming->starts == 1 &&
                          !incoming->race_team.empty() && incoming->race_team.back() == target_team &&
                          outgoing && outgoing->starts == 5,
                      "the confirmed replacement receives the next result and the outgoing driver keeps all five starts");
            }
        }
        c.unload();
    }
    g.refuse_all = g.seats_ignored = g.seats_follow_driver_look = false;
    g.pick("intensity", old_intensity);
    g.pick("rumours", old_rumours);
    g.toggle("protect_teammate", old_settings.protect_teammate);
    g.toggle("living_market", old_settings.living);
    g.toggle("team_plans", old_settings.strategies);
    g.toggle("midseason", old_settings.midseason);
    end();
}
