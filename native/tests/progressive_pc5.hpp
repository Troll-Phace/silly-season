// Callback regressions for provider catalogue updates that add runtime-assigned teams.
#pragma once

namespace pc5_slot_fixture {

constexpr int extra_slot = 12;

void add_slot(const std::string &id)
{
    g_real_slots[extra_slot] = id;
    g_real["slots"].if_array()->push_back(json::Value::object({
        {"slot", extra_slot}, {"team", id}, {"team_stat_id", -1}}));
    for (int year = g_real_first; year <= g_real_last; ++year)
        g_real["seasons"][std::to_string(year)]["teams"].if_array()->push_back(json::Value::object({
            {"slot", extra_slot}, {"kind", "filler"}, {"name", "Fixture Racing"}, {"code", "FIX"},
            {"drivers", json::Array{}}}));
}

void open(Career &career, ::fake::Game &game)
{
    career.load();
    career.enter_hub();
    game.frames(2.5);
}

// Team HQ can still report the just-finished race when a previously saved market is reopened.
class CompletedWeekend {
public:
    explicit CompletedWeekend(int round)
        : round_(round), weekend_(::fake::calendar_weekends.at(round - 1).begin(),
                                 ::fake::calendar_weekends.at(round - 1).end()), session_(0xa0)
    {
        ::fake::put32(session_, 0x08, gp_session);
        ::fake::put32(session_, 0x10, 1);
        ::fake::put32(weekend_, 0x23c, 1);
        ::fake::putp(weekend_, 0x220, session_.data());
        ::fake::putp(weekend_, 0x228, session_.data() + session_.size());
        ::fake::putp(::fake::weekends, (round_ - 1) * sizeof(uintptr_t), weekend_.data());
    }

    void finish(Career &career, ::fake::Game &game)
    {
        career.finish_race();
        game.round = round_;
        ::fake::put32(::fake::sessions.back(), 0x20, gp_session);
        visit(career, game);
    }

private:
    static constexpr uint32_t gp_session = 15;
    int round_;
    std::vector<uint8_t> weekend_, session_;
};

void round_six_reload(::fake::Game &g, const json::Value &baseline)
{
    begin("PC5: an empty provider slot added by an update does not hold a saved 2017 market");
    Career c(g, baseline, "f1_career_2026", "driver_career_sw_progressive:5cc5000000000001", "lewis_hamilton");
    c.group = kRealGroup;
    c.reported_year = 2017;
    Pc1History fixture(c);
    Pc1History::publish(fixture.historical);
    ::fake::set_calendar(std::vector<uint8_t>(24, 0));
    open(c, g);
    for (int race = 1; race < 6; ++race) {
        if (race == 1) {
            auto order = race_order(c);
            std::iter_swap(order.begin(), std::find(order.begin(), order.end(), g.driver_stats.at(c.human)));
            ::fake::add_round(order);
            ::fake::publish_standings();
            ++g.round;
        } else {
            c.finish_race();
        }
        ::fake::put32(::fake::season, 0x2a0, static_cast<uint32_t>(g.round - 1));
        visit(c, g);
    }
    CompletedWeekend sixth(6);
    sixth.finish(c, g);
    c.game_save();
    c.unload();

    const auto path = storage_path(c.id), key = c.id + "|" + kAddon;
    const auto *original_player = g_state.driver(c.human);
    const bool reference_ok = g.files.count(path) && g.career_data.count(key) && g_state.round == 6 &&
                              g_state.results_read == 6 && original_player && original_player->starts == 6 &&
                              original_player->points >= 25;
    check(reference_ok, "the original 20-seat catalogue saved both copies after six classified races");
    if (!reference_ok) {
        ::fake::set_calendar({});
        end();
        return;
    }
    const auto prior_copies = std::pair{g.files.at(path), g.career_data.at(key)};
    const int points = original_player->points;
    const int news_id = g_state.next_news_id;
    const auto result_keys = g_state.result_keys;
    const auto seat_actions = g.seat_log.size();
    const std::string extra = "swp_team12_26";
    add_slot(extra);
    const json::Value valid_catalogue = g_real;

    auto check_held = [&](const char *message) {
        const int writes = g.data_sets, storage = progressive_storage_writes(g, c);
        open(c, g);
        c.game_save();
        visit(c, g);
        const bool held = !market_active() && g_ov.waiting_lineup;
        c.unload();
        check(held && g.files.count(path) && g.career_data.count(key) && g.files.at(path) == prior_copies.first &&
                  g.career_data.at(key) == prior_copies.second &&
                  g.data_sets == writes && progressive_storage_writes(g, c) == storage && g.seat_log.size() == seat_actions,
              message);
        g.files[path] = prior_copies.first;
        g.career_data[key] = prior_copies.second;
        g_real = valid_catalogue;
        Pc1History::publish(fixture.historical);
    };

    g_real["schema_version"] = 2;
    check_held("an unsupported schema keeps both original save copies byte-identical on hold");
    g_real["slots"].if_array()->push_back(json::Value::object({
        {"slot", extra_slot}, {"team", "swp_conflicting_slot"}, {"team_stat_id", -1}}));
    check_held("contradictory declarations of the same slot hold without writes");
    auto misplaced = fixture.historical;
    auto ai = std::find_if(misplaced.begin(), misplaced.end(), [](const Pc1Row &row) { return !row.seat.human; });
    ai->seat.team = 807;
    g.team_stats[extra] = 807;
    Pc1History::publish(misplaced);
    check_held("even with an SDK stat, a driver moved into an empty filler slot keeps the market on hold");
    g.team_stats.erase(extra);

    auto preserved = [&] {
        const auto *player = g_state.driver(c.human);
        return market_active() && g_ov.year == 2017 && g_state.round == 6 && g_state.results_read == 6 &&
               player && player->starts == 6 && player->points == points && g_state.next_news_id == news_id &&
               g_state.result_keys == result_keys && g.seat_log.size() == seat_actions;
    };
    open(c, g);
    check(preserved(), "the 2017 career resumes with six races, the same points and no duplicate news");
    c.game_save();
    c.unload();
    open(c, g);
    ss::State saved;
    check(preserved() && g.files.at(path) == g.career_data.at(key) &&
              ss::from_json(saved, json::parse(g.files.at(path))) && saved.career == c.id && saved.round == 6,
          "a second reload preserves the verified slot and its matching save copies");
    c.unload();
    ::fake::set_calendar({});
    end();
}

void malformed_schedule(::fake::Game &g, const json::Value &baseline)
{
    begin("PC5: independent GP participants do not excuse malformed schedule data");
    Career c(g, baseline, "f1_career_2026", "driver_career_sw_progressive:5cc5000000000003", "lewis_hamilton");
    c.group = kRealGroup;
    c.reported_year = 2017;
    Pc1History fixture(c);
    auto moved = fixture.historical;
    auto a = std::find_if(moved.begin(), moved.end(), [](const Pc1Row &row) { return !row.seat.human; });
    auto b = std::find_if(std::next(a), moved.end(), [&](const Pc1Row &row) {
        return !row.seat.human && row.seat.team != a->seat.team;
    });
    std::swap(a->driver, b->driver);
    std::swap(a->seat.driver, b->seat.driver);
    std::swap(a->look, b->look);
    const auto &out = fixture.historical.front();
    auto incoming = *std::find_if(fixture.initial.begin(), fixture.initial.end(), [&](const Pc1Row &row) {
        return !row.seat.human && row.seat.driver != out.seat.driver;
    });
    incoming.look = 16902;
    Pc1History::add_look(2017, incoming, incoming.look);
    json::Value change = json::Value::object({{"round", 3}, {"real_round_count", 20}, {"slot", fixture.slot_of.at(out.seat.team)},
        {"seat", out.seat.seat}, {"out", out.driver}, {"in", incoming.driver}, {"kind", "stand_in"}, {"until_round", 4},
        {"track", 2}, {"look", json::Value::object({{"stat_id", incoming.look}})}});
    auto &changes = g_real["seasons"]["2017"]["changes"];
    changes = json::Array{change};
    std::vector<uint8_t> tracks(20);
    for (size_t i = 0; i < tracks.size(); ++i)
        tracks[i] = static_cast<uint8_t>(i);
    ::fake::set_calendar(tracks);
    g.rounds = static_cast<int>(tracks.size());
    ProgressiveGpRoster first, next;
    Pc1History::publish(fixture.historical);
    open(c, g);
    first.publish(1, moved);
    Pc1History::publish(moved);
    visit(c, g);
    c.game_save();
    const auto path = storage_path(c.id), key = c.id + "|" + kAddon;
    const bool divergent = market_active() && g_state.historical_lineup_diverged && g_state.round == 0 &&
                           g.files.count(path) && g.career_data.count(key);
    check(divergent, "the valid schedule and exact GP participants first establish a divergent roster");
    if (divergent) {
        c.unload();
        const auto before = std::pair{g.files.at(path), g.career_data.at(key)};
        const int news = g_state.next_news_id;
        first.completed();
        c.finish_race();
        ::fake::put32(::fake::sessions.back(), 0x20, 15);
        ::fake::put32(::fake::season, 0x2a0, 1);
        next.publish(2, moved);
        auto malformed = [&](const char *field, json::Value bad, const char *label) {
            changes[0] = change;
            changes[0][field] = std::move(bad);
            const int writes = g.data_sets, storage_writes = progressive_storage_writes(g, c);
            open(c, g);
            c.game_save();
            const bool held = !market_active() && g_ov.waiting_lineup && g_state.round == 0 && g_state.next_news_id == news;
            c.unload();
            check(held &&
                      g.files.at(path) == before.first && g.career_data.at(key) == before.second &&
                      g.data_sets == writes && progressive_storage_writes(g, c) == storage_writes && g.seat_log.empty(),
                  label);
            g.files[path] = before.first;
            g.career_data[key] = before.second;
        };
        malformed("kind", "unknown_change", "an unknown change kind holds despite independently confirmed participants");
        malformed("out", fixture.historical.back().driver,
                  "an incorrect outgoing driver holds despite independently confirmed participants");
        malformed("until_round", 3, "an invalid stand-in duration holds despite independently confirmed participants");
        changes[0] = change;
        open(c, g);
        check(market_active() && g_state.historical_lineup_diverged && g_state.round == 1 && player_starts() == 1,
              "restoring the valid schedule lets the same participant evidence advance exactly one GP");
    }
    c.unload();
    ::fake::set_calendar({});
    end();
}

void runtime_slot(::fake::Game &g, const json::Value &baseline)
{
    begin("PC5: runtime team lookup is refreshed on reload and scoped to the new season at rollover");
    const std::string extra = "swp_fixture_new_team";
    const std::string successor = "swp_fixture_second_team";
    Career c(g, baseline, "f1_career_2026", "driver_career_sw_progressive:5cc5000000000002", "lewis_hamilton");
    c.group = kRealGroup;
    c.reported_year = 2017;
    Pc1History fixture(c);
    // Reserve two distinct provider labels by repurposing the original empty Cadillac slot.
    const int first_slot = fixture.slot_of.at(g.team_stats.at("gm_cadillac_26"));
    g_real_slots[first_slot] = extra;
    for (auto &declaration : *g_real["slots"].if_array())
        if (declaration["slot"].as_int() == first_slot) {
            declaration["team"] = extra;
            declaration["team_stat_id"] = -1;
        }
    add_slot(successor);
    const auto player = *std::find_if(fixture.historical.begin(), fixture.historical.end(),
                                      [](const Pc1Row &row) { return row.seat.human; });
    const auto add_person = [&](const Pc1Row &row) {
        Pc1History::add_look(2017, row, row.look);
        g_real["pool"].if_array()->push_back(json::Value::object({
            {"driver", row.driver}, {"stat_id", static_cast<int>(row.seat.driver)}}));
    };
    const Pc1Row former_seat{{5400, player.seat.team, player.seat.seat, false}, "pc5_new_stock_seat", 15741};
    const Pc1Row teammate{{5401, 0, 1, false}, "pc5_new_teammate", 15742};
    add_person(former_seat);
    add_person(teammate);
    auto seat_record = [](const Pc1Row &row, int position, int look_offset) {
        return json::Value::object({{"driver", row.driver}, {"position", position},
            {"look", json::Value::object({{"stat_id", row.look + look_offset}})}});
    };
    for (int year : {2017, 2018}) {
        const int look_offset = (year - 2017) * 1000;
        const int active_slot = year == 2017 ? first_slot : extra_slot;
        for (auto &team : *g_real["seasons"][std::to_string(year)]["teams"].if_array()) {
            if (team["slot"].as_int() == fixture.slot_of.at(player.seat.team)) {
                for (auto &seat : *team["drivers"].if_array())
                    if (seat["position"].as_int() == player.seat.seat)
                        seat = seat_record(former_seat, player.seat.seat, look_offset);
            } else if (team["slot"].as_int() == active_slot) {
                team["kind"] = "real";
                team["drivers"] = json::Array{seat_record(player, 0, look_offset), seat_record(teammate, 1, look_offset)};
            }
        }
    }

    auto publish = [&](uint32_t assigned_stat, int look_offset = 0) {
        auto rows = fixture.historical;
        *std::find_if(rows.begin(), rows.end(), [](const Pc1Row &row) { return row.seat.human; }) = former_seat;
        auto new_player = player, new_mate = teammate;
        new_player.seat.team = new_mate.seat.team = assigned_stat;
        new_player.seat.seat = 0;
        rows.push_back(new_player);
        rows.push_back(new_mate);
        for (auto &row : rows)
            row.look += look_offset;
        Pc1History::publish(rows);
        ::fake::career_state.player_team = assigned_stat << 16;
    };
    g.rounds = 2;
    ::fake::set_calendar({0, 1});
    constexpr uint32_t first_stat = 807, next_stat = 813;
    publish(first_stat);
    const int writes = g.data_sets;
    auto held = [&](const char *message) {
        open(c, g);
        c.game_save();
        const bool held_market = !market_active() && g_ov.waiting_lineup;
        c.unload();
        check(held_market && !pc1_has_save(g, c.id) && g.data_sets == writes && g.seat_log.empty(), message);
    };
    held("an active provider slot waits for the SDK label lookup before claiming any race seats");
    g.team_stats[extra] = player.seat.team;
    held("a runtime stat that aliases another constructor still holds without writes");
    g.team_stats[extra] = rows::kNoKey >> 16;
    held("a successful lookup returning the reserved no-team stat still holds without writes");

    g.team_stats[extra] = first_stat;
    auto active_identity = [&] {
        const auto *team = g_state.team(extra);
        return market_active() && team && team->active && team->stat == -1 && g_state.player_team == extra &&
               team->seats[0] == c.human && team->seats[1] == teammate.driver;
    };
    open(c, g);
    check(active_identity(), "the active provider team uses the verified runtime stat and has the human in its own seat");
    c.game_save();
    c.unload();
    g.team_stats[extra] = next_stat;
    publish(next_stat);
    open(c, g);
    const bool remapped = active_identity();
    check(remapped, "the restored stable team resolves to a different SDK stat without losing the human or their teammate");
    if (remapped) {
        c.finish_race();
        ::fake::put32(::fake::season, 0x2a0, 1);
        visit(c, g);
        CompletedWeekend final_gp(2);
        final_gp.finish(c, g);
        check(g_state.round == 2 && player_starts() == 2, "both races count with the runtime-assigned constructor");
        c.next_season();
        ::fake::set_calendar({0, 1});
        ::fake::put32(::fake::season, 0x2a0, 0);
        // The SDK can still resolve the old label even though the two teams never race in the same year.
        g.team_stats[successor] = next_stat;
        publish(next_stat, 1000);
        c.reported_year = 2018;
        visit(c, g);
        const auto *retired = g_state.team(extra);
        check(market_active() && g_state.year == 2018 && g_state.round == 0 && retired && !retired->active &&
                  retired->seats[0].empty() && retired->seats[1].empty() && g.seat_log.empty(),
              "the outgoing slot leaves the race field and the market without a seat write");
        const auto *entered = g_state.team(successor);
        check(team_by_stat(next_stat) == successor && g_state.player_team == successor && entered && entered->active &&
                  entered->seats[0] == c.human && entered->seats[1] == teammate.driver,
              "the reused stat belongs to the new season's team even while the SDK also resolves the outgoing label");
    }
    c.unload();
    ::fake::set_calendar({});
    end();
}

} // namespace pc5_slot_fixture

void progressive_slot_update(::fake::Game &g, const json::Value &baseline)
{
    const bool midseason = settings().midseason;
    g.toggle("midseason", false);
    pc5_slot_fixture::round_six_reload(g, baseline);
    pc5_slot_fixture::malformed_schedule(g, baseline);
    pc5_slot_fixture::runtime_slot(g, baseline);
    g.toggle("midseason", midseason);
}
