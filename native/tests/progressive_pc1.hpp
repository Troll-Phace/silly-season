// Synthetic Progressive grid sequences for plugin_test.cpp. The catalogue and look IDs are original test data.
#pragma once

struct Pc1Row {
    Career::Seat seat;
    std::string driver;
    int look;
};

struct Pc1History {
    std::vector<Pc1Row> initial, historical;
    std::map<uint32_t, int> slot_of;

    explicit Pc1History(const Career &c)
    {
        g_real = json::Value::object({});
        g_real["schema_version"] = 1;
        g_real["data_group"] = kRealGroup;
        g_real_slots.clear();
        g_real_looks.clear();
        g_real_stats.clear();
        g_real_look_ids.clear();
        g_real_first = 2017;
        g_real_last = 2026;

        for (const Career::Seat &seat : c.seats()) {
            const std::string team = c.team_of_stat(seat.team);
            const int proposed_look = 10000 + static_cast<int>(initial.size());
            initial.push_back({seat, c.by_stat.at(seat.driver), proposed_look});
            if (!slot_of.count(seat.team)) {
                const int slot = static_cast<int>(slot_of.size()) + 1;
                slot_of.emplace(seat.team, slot);
                g_real_slots[slot] = team;
            }
            if (team == "gm_cadillac_26")
                continue;
            const int index = static_cast<int>(historical.size());
            Pc1Row row{seat, seat.human ? c.human : "pc1_driver_" + std::to_string(index), 11000 + index};
            if (!seat.human)
                row.seat.driver = static_cast<uint32_t>(1000 + index);
            historical.push_back(std::move(row));
        }
        for (const Pc1Row &row : initial)
            add_look(2026, row, row.look);
        for (const Pc1Row &row : historical) {
            add_look(2017, row, row.look);
            add_look(2018, row, row.look + 1000);
        }

        // Seed the history loader's in-memory data. Career input and effects go through the fake API.
        json::Array slots;
        for (const auto &[stat, slot] : slot_of)
            slots.push_back(json::Value::object({{"slot", slot}, {"team", g_real_slots.at(slot)},
                                                 {"team_stat_id", static_cast<int>(stat)}}));
        g_real["slots"] = std::move(slots);
        json::Array years;
        for (int year = g_real_first; year <= g_real_last; ++year) {
            years.emplace_back(year);
            json::Array teams, calendar;
            const auto &grid = year == 2026 ? initial : historical;
            for (const auto &[slot, team] : g_real_slots) {
                json::Array drivers;
                for (const Pc1Row &row : grid)
                    if (slot_of.at(row.seat.team) == slot) {
                        const int look = row.look + (year == 2018 ? 1000 : 0);
                        drivers.push_back(json::Value::object({{"driver", row.driver}, {"position", row.seat.seat},
                                                               {"look", json::Value::object({{"stat_id", look}})}}));
                    }
                std::string name(team), code = "F1";
                if (year != 2026 && team == "forceindia_26") {
                    name = "Force India";
                    code = "FIN";
                }
                if (year != 2026 && team == "sauber_26") {
                    name = "Sauber";
                    code = "SAU";
                }
                const char *kind = drivers.empty() ? "filler" : "real";
                teams.push_back(json::Value::object({{"slot", slot}, {"kind", kind}, {"name", name}, {"code", code},
                                                      {"team_ref", team == "forceindia_26" ? "game/pc1_force" : ""},
                                                      {"drivers", json::Value(std::move(drivers))}}));
            }
            for (int round = 1; round <= (year == 2026 ? 24 : 20); ++round)
                calendar.push_back(json::Value::object({{"round", round}, {"track", round - 1}}));
            auto &season = g_real["seasons"][std::to_string(year)];
            season["teams"] = std::move(teams);
            season["calendar"] = std::move(calendar);
            season["changes"] = json::Array{};
        }
        g_real["years"] = std::move(years);
        json::Array pool;
        for (const Pc1Row &row : historical)
            pool.push_back(json::Value::object({{"driver", row.driver}, {"stat_id", static_cast<int>(row.seat.driver)}}));
        for (const Pc1Row &row : initial)
            if (!row.seat.human)
                pool.push_back(json::Value::object({{"driver", row.driver}, {"stat_id", static_cast<int>(row.seat.driver)}}));
        g_real["pool"] = std::move(pool);
        // The last default car carries a look absent from the catalog. The other 21 match the final year.
        if (!initial.empty())
            initial.back().look = 13000;
        g_real_ok = true;
    }

    static void add_look(int year, const Pc1Row &row, int look)
    {
        g_real_looks[year].insert(static_cast<uint32_t>(look));
        g_real_look_ids[static_cast<uint32_t>(look)] = row.driver;
        g_real_stats[static_cast<uint32_t>(row.seat.driver)] = row.driver;
    }

    static void publish(const std::vector<Pc1Row> &grid)
    {
        ::fake::rows.clear();
        for (const Pc1Row &r : grid)
            ::fake::add_row(r.seat.driver, r.seat.team, r.seat.seat, r.seat.human, r.look);
        ::fake::publish();
    }
};

bool pc1_has_save(const ::fake::Game &g, const std::string &id)
{
    return g.files.count(storage_path(id)) || g.career_data.count(id + "|" + kAddon);
}

void pc1_check_save(const ::fake::Game &g, const std::string &id, const char *stage, int year, bool real)
{
    auto file = g.files.find(storage_path(id));
    auto core = g.career_data.find(id + "|" + kAddon);
    const bool exists = file != g.files.end() && core != g.career_data.end();
    json::Value payload = exists ? json::parse(file->second) : json::Value{};
    const bool metadata = payload["career"].as_string() == id && payload["year"].as_int() == year &&
                          payload["real"].is_bool() && payload["real"].as_bool() == real &&
                          payload["season_index"].as_int(-1) == 0 && payload["round"].as_int(-1) == 0;
    check(exists && file->second == core->second && metadata,
          std::string(stage) + ": both save copies hold this career, season 0, round 0, " + std::to_string(year) +
              (real ? " / history mode" : " / normal market"));
}

bool pc1_mode(int year, bool real)
{
    return g_loaded && g_state.season_index == 0 && g_state.year == year && g_state.real == real &&
           g_ov.year == year && g_ov.real == real;
}

void pc1_check_pending(const ::fake::Game &g, const Career &c, const char *stage)
{
    check(g_loaded && g_state.career == c.id && g_state.season_index < 0 && g_state.round == 0 && g_ov.waiting_year &&
              !pc1_has_save(g, c.id) && g.seat_log.empty(),
          std::string(stage) + ": waits with no initialized market, save copies or seat writes");
}

void pc1_check_grid(const Career &c, const std::vector<Pc1Row> &grid, const char *stage)
{
    bool matches = c.seats().size() == grid.size();
    for (const Pc1Row &row : grid) {
        const ss::Team *team = g_state.team(c.team_of_stat(row.seat.team));
        matches = matches && team && team->seats[static_cast<size_t>(row.seat.seat)] == row.driver;
    }
    check(matches && g_state.player == c.human, std::string(stage) + ": player and all 20 historical drivers in their seats");
}

int progressive_storage_writes(const ::fake::Game &g, const Career &c)
{
    const auto it = g.writes.find(storage_path(c.id));
    return it == g.writes.end() ? 0 : it->second;
}

void progressive_delayed_grid(::fake::Game &g, const json::Value &baseline)
{
    begin("PC2: a temporary 2026 grid waits for the owner's year and exact 2017 lineup");
    Career c(g, baseline, "f1_career_2026", "f1_career_sw_progressive.driver_career:{pc2-delayed}", "lewis_hamilton");
    c.group = kRealGroup;
    Pc1History fixture(c);
    teams::Identity identity;
    identity.names.title = Text::literal("Force India");
    identity.names.code = "FOR";
    identity.colours.menu = Colour("#F596C8");
    g.registry.stock(teams::identities, "pc1_force", identity);
    Pc1History::publish(fixture.initial);
    g.rounds = 20;
    const int writes = g.data_sets;
    c.load();
    c.enter_hub();
    g.frames(2.5);
    check(c.seats().size() == 22, "the first HQ sees the published 22-car grid");
    c.game_save();
    pc1_check_pending(g, c, "temporary default grid");

    // Even the complete historical rows are insufficient on their own.
    Pc1History::publish(fixture.historical);
    visit(c, g);
    c.game_save();
    pc1_check_pending(g, c, "historical grid before the owner reports its year");

    Pc1History::publish(fixture.initial);
    c.reported_year = 2017;
    visit(c, g);
    c.game_save();
    check(g_ov.display_year == 2017 && g_ov.waiting_lineup && !g_ov.market_year_conflict && g_ov.news.empty(),
          "the owner's late year displays a lineup hold while the grid is still temporary");
    check(g_ov.catalogue_grid && g_ov.grid.size() == 10 &&
              std::none_of(g_ov.grid.begin(), g_ov.grid.end(), [](const UiTeam &t) { return t.seat[0].player || t.seat[1].player; }),
          "the temporary modern field gives way to the labelled historical entry list without a guessed player seat");
    pc1_check_pending(g, c, "owner year with the temporary grid");
    check(progressive_storage_writes(g, c) == 0 && g.data_sets == writes, "all pending visits and save hooks issue zero writes");

    Pc1History::publish(fixture.historical);
    visit(c, g);
    check(pc1_mode(2017, true), "the year and exact grid initialize the 2017 history market");
    const auto *force_india = g_ov.team_card("forceindia_26");
    const auto *sauber = g_ov.team_card("sauber_26");
    check(force_india && force_india->name == "Force India" && force_india->code == "FOR" && force_india->col == 0xF596C8,
          "the verified 2017 market uses Force India's historical name, code and effective era colour");
    check(sauber && sauber->name == "Sauber" && sauber->code == "SAU" && sauber->col == 0x808080,
          "the verified 2017 market uses a neutral badge when Sauber's effective identity is absent");
    const auto *unseated = g_state.driver("lando_norris");
    const auto *unseated_card = g_ov.card("lando_norris");
    check(unseated && unseated->team.empty() && unseated->contract == 2027 && unseated_card && unseated_card->contract == -1,
          "the verified 2017 driver card masks an unseated driver's retained 2027 baseline contract");
    const auto *seated = g_state.driver(g_state.player);
    const auto *seated_card = g_ov.card(g_state.player);
    check(seated && !seated->team.empty() && seated->contract >= 2017 && seated_card && seated_card->contract == seated->contract,
          "the seated driver's historical contract stays visible");
    pc1_check_grid(c, fixture.historical, "late 2017 grid");
    pc1_check_save(g, c.id, "late 2017 grid", 2017, true);
    check(g_state.rounds == 20 && progressive_storage_writes(g, c) == 1 && g.data_sets == writes + 1,
          "confirmation creates both save copies once using the career calendar");
    const auto next_news = g_state.next_news_id;
    const auto starting_grid = g_state.team("sauber_26")->seats;
    visit(c, g);
    c.game_save();
    c.unload();
    check(g_state.season_index == 0 && g_state.round == 0 && g_state.next_news_id == next_news &&
              g_state.team("sauber_26")->seats == starting_grid && g.seat_log.empty(),
          "an unchanged HQ revisit, save and unload preserve the opening grid and produce no duplicate news");
    end();
}

void progressive_grid_ambiguity(::fake::Game &g, const json::Value &baseline)
{
    begin("PC2: distinguish valid 2017 rows from partial, mixed and misidentified grids after a career switch");
    Career c(g, baseline, "f1_career_2026", "f1_career_sw_progressive.driver_career:{pc2-ambiguous}", "lewis_hamilton");
    c.group = kRealGroup;
    Pc1History fixture(c);
    g.rounds = 20;
    const int writes = g.data_sets;
    Pc1History::publish({});
    c.load();
    c.enter_hub();
    g.frames(2.5);
    check(!g_grid_read_now, "an empty grid can't be read for the second career");
    pc1_check_pending(g, c, "missing rows after career switch");

    auto try_grid = [&](const std::vector<Pc1Row> &rows, const char *label) {
        Pc1History::publish(rows);
        visit(c, g);
        c.game_save();
        pc1_check_pending(g, c, label);
    };
    try_grid(fixture.historical, "prior slot's owner year does not authorize this slot");
    c.reported_year = 2017;
    auto rows = fixture.historical;
    rows.pop_back();
    try_grid(rows, "one seat missing");

    rows = fixture.historical;
    for (size_t i = 5; i < rows.size(); ++i)
        rows[i].look = -1;
    try_grid(rows, "five matching looks");

    rows = fixture.historical;
    for (size_t i = rows.size() / 2; i < rows.size(); ++i)
        rows[i].look += 1000;
    try_grid(rows, "ten looks each from 2017 and 2018");

    rows = fixture.historical;
    rows.back().seat.seat = rows[rows.size() - 2].seat.seat;
    try_grid(rows, "two rows for one seat");

    rows = fixture.historical;
    rows.back().seat.driver = rows[rows.size() - 2].seat.driver;
    try_grid(rows, "the same raw driver in two seats with individually correct looks");

    rows = fixture.historical;
    rows.back().seat.driver = 2900;
    try_grid(rows, "unknown raw driver with the correct look");

    Pc1History::publish(fixture.historical);
    for (size_t i = 0; i < fixture.historical.size(); ++i)
        if (fixture.historical[i].seat.human) {
            const uint32_t stock_stat = fixture.historical[i].seat.driver;
            ::fake::put32(::fake::rows, i * 0x88 + 0x50, (stock_stat << 16) | 5);
        }
    visit(c, g);
    pc1_check_pending(g, c, "a created driver key sharing the expected human's raw stat and look");

    Pc1History::publish(fixture.historical);
    for (const std::string current : {std::string{}, std::string("other-slot")}) {
        c.leave_hub();
        c.context();
        g.career_id = current;
        c.at_hub = true;
        g.fire("career.hub", 1, c.mode, &::fake::career_state);
        g.hook("career.hub");
        g.frames(2.5);
        c.game_save();
        pc1_check_pending(g, c, current.empty() ? "missing current slot" : "current slot differs from career context");
    }
    check(progressive_storage_writes(g, c) == 0 && g.data_sets == writes, "ambiguous visits issue no save writes");

    rows = fixture.historical;
    std::reverse(rows.begin(), rows.end());
    Pc1History::publish(rows);
    visit(c, g);
    check(pc1_mode(2017, true), "the complete 2017 grid initializes in reverse row order");
    pc1_check_grid(c, fixture.historical, "reordered 2017 grid");
    pc1_check_save(g, c.id, "reordered 2017 grid", 2017, true);
    c.unload();
    end();
}

void check_held_historical_grid(const Career &c, const std::vector<Pc1Row> &rows)
{
    check(!g_ov.catalogue_grid && g_ov.grid.size() * 2 == rows.size(), "the held overlay shows all 20 observed race seats");
    bool seats_match = true;
    int players = 0;
    for (const auto &row : rows) {
        auto team = std::find_if(g_ov.grid.begin(), g_ov.grid.end(), [&](const UiTeam &t) {
            return t.id == c.team_of_stat(row.seat.team);
        });
        if (team == g_ov.grid.end()) {
            seats_match = false;
            continue;
        }
        const auto &seat = team->seat[static_cast<size_t>(row.seat.seat)];
        players += seat.player;
        seats_match = seats_match && !seat.name.empty() && seat.player == row.seat.human;
        if (row.seat.human)
            seats_match = seats_match && seat.name == (g_ov.es ? "Tú" : "You");
    }
    check(seats_match && players == 1, "each observed seat appears under its team and position, with one player");
    const auto force_india = std::find_if(g_ov.grid.begin(), g_ov.grid.end(),
                                         [](const UiTeam &t) { return t.id == "forceindia_26"; });
    const auto sauber = std::find_if(g_ov.grid.begin(), g_ov.grid.end(),
                                    [](const UiTeam &t) { return t.id == "sauber_26"; });
    check(force_india != g_ov.grid.end() && force_india->name == "Force India" &&
              sauber != g_ov.grid.end() && sauber->name == "Sauber",
          "the observed lineup uses 2017 team branding");
}

// Reproduce the QA sequence in one process, exercising its actual callback and storage boundaries.
void progressive_career_lifecycle(::fake::Game &g, const json::Value &baseline)
{
    begin("Progressive lifecycle: existing career, new career, slot binding, reload and reused provisional ID");
    const std::string previous_id = "driver_career_sw_progressive:1010101010101010";
    const std::string promoted_id = "driver_career_sw_progressive:2020202020202020";
    const std::string temporary_id = "f1_career_sw_progressive.driver_career:new1";
    auto calendar = [&] {
        std::vector<uint8_t> tracks(20);
        for (size_t i = 0; i < tracks.size(); ++i)
            tracks[i] = static_cast<uint8_t>(i);
        ::fake::set_calendar(tracks);
        g.rounds = 20;
    };
    auto finish = [&](Career &c) {
        c.finish_race();
        ::fake::put32(::fake::season, 0x2a0, static_cast<uint32_t>(g.round - 1));
        visit(c, g);
    };

    Career previous(g, baseline, "f1_career_2026", previous_id, "lewis_hamilton");
    previous.group = kRealGroup;
    previous.reported_year = 2017;
    Pc1History old_history(previous);
    Pc1History::publish(old_history.historical);
    calendar();
    previous.load();
    previous.enter_hub();
    g.frames(2.5);
    for (int i = 0; i < 3; ++i)
        finish(previous);
    previous.game_save();
    previous.unload();
    const auto previous_path = storage_path(previous_id), previous_key = previous_id + "|" + kAddon;
    const bool previous_saved = g.files.count(previous_path) && g.career_data.count(previous_key);
    check(g_state.round == 3 && g_state.results_read == 3 && previous_saved,
          "the previous career has three classified rounds in its own slot");
    if (!previous_saved) {
        end();
        return;
    }
    const auto previous_file = g.files.at(previous_path);
    const auto previous_core = g.career_data.at(previous_key);
    const auto previous_revision = g_state.revision;

    Career fresh(g, baseline, "f1_career_2026", temporary_id, "lewis_hamilton");
    fresh.group = kRealGroup;
    Pc1History fresh_history(fresh);
    Pc1History::publish(fresh_history.historical);
    calendar();
    const auto writes = g.writes;
    const int data_sets = g.data_sets, needs = g.needs;
    const auto seat_actions = g.seat_log.size();
    fresh.create();
    fresh.enter_hub();
    g.frames(2.5);
    fresh.game_save();
    check(g_ov.waiting_year && g_ov.display_year == 0 && g_ov.standings.empty() && g_ov.news.empty(),
          "new career does not inherit the existing slot's year, standings or news");

    g.set_career(previous_id, fresh.group, 2017);
    g.hook("career.hub");
    g.frames(2.5);
    check(g_ov.waiting_year && g_ov.display_year == 0, "a context report from the previous career cannot release the hold");

    fresh.reported_year = 2017;
    Pc1History::publish(fresh_history.initial);
    visit(fresh, g);
    fresh.game_save();
    check(g_ov.display_year == 2017 && g_ov.waiting_year,
          "the owner year still waits for the complete historical grid");

    Pc1History::publish(fresh_history.historical);
    visit(fresh, g);
    check(pc1_mode(2017, true) && market_active() && !g_ov.waiting_year && g_ov.round == 0,
          "a verified new career opens in the reported season before a permanent ID exists");
    pc1_check_grid(fresh, fresh_history.historical, "verified temporary career");
    finish(fresh);
    const auto sequence = g_state.next_news_id;
    const auto fingerprint = g_state.result_keys;
    fresh.game_save();
    visit(fresh, g);
    check(g_state.round == 1 && g_state.results_read == 1 && player_starts() == 1 &&
              !fingerprint.empty() && g_state.result_keys == fingerprint && g_state.next_news_id == sequence,
          "duplicate HQ and save callbacks keep one classified round in the temporary market");
    g.career_id.clear();
    g.hook("career.hub");
    g.frames(2.5);
    fresh.game_save();
    check(!market_active() && g_ov.waiting_year && g_state.result_keys == fingerprint,
          "loss of slot identity pauses the temporary market without clearing the counted GP");
    visit(fresh, g);
    check(market_active() && player_starts() == 1 && g_state.result_keys == fingerprint,
          "the same temporary slot recovers without recounting the GP");
    check(g.writes == writes && g.data_sets == data_sets && g.needs == needs &&
              g.seat_log.size() == seat_actions && !pc1_has_save(g, temporary_id),
          "temporary career never writes addon state, save metadata or seats");

    fresh.id = promoted_id;
    fresh.context();
    g.fail_writes.insert(storage_path(promoted_id));
    g.fail_data_set = true;
    fresh.game_save();
    visit(fresh, g);
    check(!pc1_has_save(g, promoted_id) && g_state.round == 1 && g_state.result_keys == fingerprint,
          "failed writes leave the new slot empty and retain the in-memory race for retry");
    g.fail_writes.erase(storage_path(promoted_id));
    g.fail_data_set = false;
    fresh.game_save();
    visit(fresh, g);
    fresh.game_save();
    const auto promoted_file = g.files.find(storage_path(promoted_id));
    const auto promoted_core = g.career_data.find(promoted_id + "|" + kAddon);
    const bool promoted_saved = promoted_file != g.files.end() && promoted_core != g.career_data.end() &&
                                promoted_file->second == promoted_core->second;
    check(g_state.career == promoted_id && market_active() && g_state.round == 1 && g_state.results_read == 1 &&
              player_starts() == 1 && g_state.result_keys == fingerprint && g_state.next_news_id == sequence &&
              promoted_saved && !pc1_has_save(g, temporary_id),
          "permanent slot receives the active market without restarting its results or news");
    check(g.files.at(previous_path) == previous_file && g.career_data.at(previous_key) == previous_core,
          "promotion leaves the previously loaded career byte-identical");
    fresh.unload();
    fresh.load();
    fresh.enter_hub();
    g.frames(2.5);
    check(g_state.career == promoted_id && market_active() && g_state.round == 1 && player_starts() == 1 &&
              g_state.result_keys == fingerprint && g_state.next_news_id == sequence,
          "reloading the permanent slot keeps the same verified market and race");
    fresh.unload();

    for (int run = 0; run < 2; ++run) {
        Career abandoned(g, baseline, "f1_career_2026", temporary_id, "lewis_hamilton");
        abandoned.group = kRealGroup;
        abandoned.reported_year = run ? 2018 : 2017;
        Pc1History reused_history(abandoned);
        auto grid = reused_history.historical;
        if (run)
            for (auto &row : grid)
                row.look += 1000;
        Pc1History::publish(grid);
        calendar();
        abandoned.create();
        abandoned.enter_hub();
        g.frames(2.5);
        check(pc1_mode(abandoned.reported_year, true) && market_active() && g_state.round == 0 &&
                  g_state.results_read == 0 && player_starts() == 0,
              "a reused temporary ID starts its own empty historical market");
        if (!run)
            finish(abandoned);
        abandoned.unload();
    }
    check(!pc1_has_save(g, temporary_id) && g.seat_log.size() == seat_actions,
          "abandoning or reusing the temporary ID does not write a market or seat changes");

    Career occupied(g, baseline, "f1_career_2026", temporary_id, "lewis_hamilton");
    occupied.group = kRealGroup;
    occupied.reported_year = 2017;
    Pc1History occupied_history(occupied);
    Pc1History::publish(occupied_history.historical);
    calendar();
    occupied.create();
    occupied.enter_hub();
    g.frames(2.5);
    check(market_active() && g_state.round == 0, "the last temporary career has a separate opening market");
    occupied.id = previous_id;
    occupied.context();
    visit(occupied, g);
    occupied.game_save();
    occupied.unload();
    check(g.files.at(previous_path) == previous_file && g.career_data.at(previous_key) == previous_core &&
              g.seat_log.size() == seat_actions,
          "existing slot data is never replaced when a temporary ID resolves to an occupied destination");

    Career resumed(g, baseline, "f1_career_2026", temporary_id, "lewis_hamilton");
    resumed.group = kRealGroup;
    resumed.reported_year = 2017;
    Pc1History resumed_history(resumed);
    Pc1History::publish(resumed_history.historical);
    calendar();
    for (int i = 0; i < 3; ++i) {
        resumed.finish_race(); // this is the same game classification as the previous slot
        ::fake::put32(::fake::season, 0x2a0, static_cast<uint32_t>(g.round - 1));
    }
    resumed.load();
    resumed.enter_hub();
    g.frames(2.5);
    check(market_active() && g_state.career == temporary_id && g_state.round == 3 && g_state.revision < previous_revision,
          "loading without a permanent ID can display the current races before selecting storage");
    resumed.id = previous_id;
    resumed.context();
    visit(resumed, g);
    resumed.game_save();
    check(market_active() && g_state.career == previous_id && g_state.round == 3 && g_state.results_read == 3 &&
              player_starts() == 3 && g_state.revision >= previous_revision &&
              g.files.at(previous_path) == g.career_data.at(previous_key) && !pc1_has_save(g, temporary_id),
          "the resumed career restores its matching permanent market without replaying classified races");
    resumed.unload();
    end();
}

void progressive_historical_rollover(::fake::Game &g, const json::Value &baseline)
{
    begin("Progressive lifecycle: verify the next historical season after the closing GP");
    Career c(g, baseline, "f1_career_2026", "driver_career_sw_progressive:3030303030303030", "lewis_hamilton");
    c.group = kRealGroup;
    c.reported_year = 2017;
    Pc1History history(c);
    Pc1History::publish(history.historical);
    std::vector<uint8_t> tracks(20);
    for (size_t i = 0; i < tracks.size(); ++i)
        tracks[i] = static_cast<uint8_t>(i);
    ::fake::set_calendar(tracks);
    g.rounds = 20;
    c.load();
    c.enter_hub();
    g.frames(2.5);
    for (int round = 1; round < g.rounds; ++round) {
        c.finish_race();
        ::fake::put32(::fake::season, 0x2a0, static_cast<uint32_t>(g.round - 1));
        visit(c, g);
    }

    // The game holds the calendar on the completed final GP before the season changes.
    constexpr uint32_t last_gp = 15;
    std::vector<uint8_t> final_session(0xa0);
    ::fake::put32(final_session, 8, last_gp);
    ::fake::put32(final_session, 0x10, 1);
    const auto &last = ::fake::calendar_weekends.back();
    std::vector<uint8_t> final_weekend(last.begin(), last.end());
    ::fake::put32(final_weekend, 0x23c, 1);
    ::fake::putp(final_weekend, 0x220, final_session.data());
    ::fake::putp(final_weekend, 0x228, final_session.data() + final_session.size());
    ::fake::putp(::fake::weekends, (g.rounds - 1) * sizeof(uintptr_t), final_weekend.data());
    c.finish_race();
    g.round = g.rounds;
    ::fake::put32(::fake::sessions.back(), 0x20, last_gp);
    visit(c, g);
    check(market_active() && g_state.year == 2017 && g_state.round == 20 && g_state.results_read == 20 &&
              player_starts() == 20,
          "the completed final GP counts once before the historical season rolls over");
    const auto key = c.id + "|" + kAddon;
    const auto path = storage_path(c.id);
    if (!g.files.count(path) || !g.career_data.count(key)) {
        c.unload();
        end();
        return;
    }
    const auto closing_file = g.files.at(path);
    const auto closing_core = g.career_data.at(key);
    const int closing_writes = g.data_sets;
    const auto seat_actions = g.seat_log.size();

    c.next_season();
    ::fake::put32(::fake::season, 0x2a0, 0);
    ::fake::set_calendar(tracks);
    auto next = history.historical;
    for (auto &row : next)
        row.look += 1000;
    Pc1History::publish(next);
    c.reported_year = 0;
    visit(c, g);
    c.game_save();
    check(!market_active() && g_ov.waiting_year && g_state.year == 2017 && g_state.round == 20 &&
              g.files.at(path) == closing_file && g.career_data.at(key) == closing_core && g.data_sets == closing_writes,
          "the new season waits for its own year while the finished season stays byte-identical");

    c.reported_year = 2018;
    visit(c, g);
    c.game_save();
    auto new_season_starts = [&] { return ::fake::Game::logged("season 2018: 0 seat(s) change", g_scenario_from); };
    check(market_active() && !g_ov.waiting_year && g_state.season_index == 1 && g_state.year == 2018 &&
              g_state.real && g_ov.year == 2018 && g_state.round == 0 && g_state.results_read == 0 &&
              player_starts() == 0 && g_state.championship.points.empty() && new_season_starts() == 1 &&
              g.files.at(path) != closing_file && g.files.at(path) == g.career_data.at(key) && g.seat_log.size() == seat_actions,
          "the verified 2018 grid rolls over exactly once and both saves have its empty standings");
    pc1_check_grid(c, next, "verified 2018 grid");
    c.unload();
    c.load();
    c.enter_hub();
    g.frames(2.5);
    check(market_active() && g_state.year == 2018 && g_state.season_index == 1 &&
              g_state.round == 0 && player_starts() == 0 && new_season_starts() == 1 && g.seat_log.size() == seat_actions,
          "reloading the first weekend does not replay the ending season or change race seats");
    c.unload();
    end();
}

void progressive_slot_storage_retry(::fake::Game &g, const json::Value &baseline)
{
    begin("Progressive lifecycle: wait for both stores before using a durable slot");
    Career c(g, baseline, "f1_career_2026", "driver_career_sw_progressive:4040404040404040", "lewis_hamilton");
    c.group = kRealGroup;
    c.reported_year = 2017;
    Pc1History history(c);
    Pc1History::publish(history.historical);
    g.rounds = 20;
    const auto path = storage_path(c.id), key = c.id + "|" + kAddon;
    c.load();
    c.enter_hub();
    g.frames(2.5);
    const auto opening = g.career_data.find(key);
    check(opening != g.career_data.end(), "the opening market writes a first revision");
    if (opening == g.career_data.end()) {
        c.unload();
        end();
        return;
    }
    const std::string older = opening->second;
    c.finish_race();
    // Distinguish restoring a newer payload from replaying the same GP onto the older one.
    g_state.next_news_id += 1000;
    visit(c, g);
    c.unload();
    const std::string newer = g.career_data.at(key);
    const auto counted_key = g_state.result_keys;
    const auto newest_revision = g_state.revision;
    const auto newest_news = g_state.next_news_id;
    check(older != newer && newest_revision > 1 && !counted_key.empty(),
          "the next revision holds a classified GP");

    for (bool busy_core : {true, false}) {
        g.files[path] = busy_core ? older : newer;
        g.career_data[key] = busy_core ? newer : older;
        const auto file = g.files.at(path), data = g.career_data.at(key);
        const int core_writes = g.data_sets, file_writes = progressive_storage_writes(g, c);
        const int required = g.needs;
        if (busy_core)
            g.fail_data_get = true;
        else
            g.fail_reads.insert(path);

        c.load();
        c.enter_hub();
        g.frames(2.5);
        c.game_save();
        visit(c, g);
        check(!market_active() && g_ov.waiting_year && g.files.at(path) == file && g.career_data.at(key) == data &&
                  g.data_sets == core_writes && progressive_storage_writes(g, c) == file_writes && g.needs == required,
              busy_core ? "unreadable career data prevents the older file from starting the market"
                        : "unreadable file prevents older career data from starting the market");

        g.fail_data_get = false;
        g.fail_reads.erase(path);
        visit(c, g);
        check(market_active() && g_state.revision >= newest_revision && g_state.round == 1 &&
                  player_starts() == 1 && g_state.result_keys == counted_key && g_state.next_news_id == newest_news,
              "the same loaded slot selects the newest revision after its store recovers");
        c.unload();
    }

    json::Value conflicting = json::parse(newer);
    conflicting["next_news_id"] = int64_t(newest_news + 1);
    const std::string other = ss::dump_save(conflicting);
    g.files[path] = newer;
    g.career_data[key] = other;
    const int conflict_writes = g.data_sets;
    c.load();
    c.enter_hub();
    g.frames(2.5);
    c.game_save();
    c.unload();
    check(!market_active() && g.data_sets == conflict_writes && g.files.at(path) == newer &&
              g.career_data.at(key) == other,
          "divergent valid copies at the same revision remain byte-identical while the market waits");

    g.career_data[key] = json::dump(json::parse(newer), 2);
    c.load();
    c.enter_hub();
    g.frames(2.5);
    check(market_active() && g_state.round == 1 && g_state.next_news_id == newest_news,
          "equivalent copies at the same revision can differ in formatting and still resume");
    c.unload();
    end();
}

void progressive_provisional_final_year(::fake::Game &g, const json::Value &baseline)
{
    begin("Progressive lifecycle: final historical year is usable with a temporary ID");
    Career c(g, baseline, "f1_career_2026", "f1_career_sw_progressive.driver_career:new1", "lewis_hamilton");
    c.group = kRealGroup;
    c.reported_year = 2026;
    Pc1History history(c);
    auto rows = history.initial;
    rows.back().look = 10000 + static_cast<int>(rows.size()) - 1;
    Pc1History::publish(rows);
    g.rounds = 24;
    const auto writes = g.writes;
    const auto ratings = g.ratings;
    const int core_writes = g.data_sets, required = g.needs;
    const auto seat_actions = g.seat_log.size();
    c.create();
    c.enter_hub();
    g.frames(2.5);
    c.game_save();
    check(market_active() && !g_ov.waiting_year && g_ov.year == 2026 && g_state.year == 2026 &&
              g_state.season_index == 0 && g_state.round == 0,
          "the final-year roster opens a verified market while its ID is temporary");
    c.unload();
    check(!pc1_has_save(g, c.id) && g.writes == writes && g.data_sets == core_writes && g.needs == required &&
              g.ratings == ratings && g.seat_log.size() == seat_actions,
          "the temporary final-year market makes no persistent changes, ratings or game seat writes");
    end();
}

void progressive_callback_variants(::fake::Game &g, const json::Value &baseline)
{
    begin("Progressive lifecycle: tracker Continue and a permanent ID first seen on Loaded");
    for (int run = 0; run < 2; ++run) {
        Career c(g, baseline, "f1_career_2026", {}, "lewis_hamilton");
        c.group = kRealGroup;
        c.id = ::fake::career_state.key;
        c.reported_year = 2017;
        Pc1History history(c);
        Pc1History::publish(history.historical);
        g.rounds = 20;
        const auto writes = g.writes;
        const int core_writes = g.data_sets, required = g.needs;
        c.load();
        c.enter_hub();
        g.frames(2.5);
        check(market_active() && g_state.round == 0 && g_state.career == c.id && player_starts() == 0,
              "a corroborated tracker ID opens a session-only market with no state from its previous use");
        c.finish_race();
        visit(c, g);
        c.game_save();
        c.unload();
        check(g_state.round == 1 && g.writes == writes && g.data_sets == core_writes && g.needs == required &&
                  !pc1_has_save(g, c.id),
              "the tracker market counts its races without writing any copy or save metadata");
    }

    Career c(g, baseline, "f1_career_2026", "f1_career_sw_progressive.driver_career:new1", "lewis_hamilton");
    c.group = kRealGroup;
    c.reported_year = 2017;
    Pc1History history(c);
    Pc1History::publish(history.historical);
    g.rounds = 20;
    const auto temporary_id = c.id;
    c.context();
    g.hook("career.created");
    c.enter_hub();
    g.frames(2.5);
    c.finish_race();
    visit(c, g);
    const auto staged_result = g_state.result_keys;
    const auto staged_news = g_state.next_news_id;
    check(market_active() && g_state.round == 1 && !staged_result.empty() && !pc1_has_save(g, temporary_id),
          "Created can verify and collect one GP before its paired Loaded event arrives");
    c.id = "driver_career_sw_progressive:5050505050505050";
    c.load();
    visit(c, g);
    c.game_save();
    check(g_state.career == c.id && market_active() && g_state.round == 1 && player_starts() == 1 &&
              g_state.result_keys == staged_result && g_state.next_news_id == staged_news &&
              g.files.count(storage_path(c.id)) && g.career_data.count(c.id + "|" + kAddon),
          "a stable ID first seen on the paired Loaded event retains the Created market");
    c.unload();
    end();
}

void progressive_legacy_display(::fake::Game &g, const json::Value &baseline, bool provisional = false)
{
    begin(provisional ? "Progressive display: a fresh provisional career leaves old 2026 addon data alone"
                      : "Progressive display: a legacy 2026 market stays out of the 2017 overlay");
    Career c(g, baseline, "f1_career_2026", provisional ? "f1_career_sw_progressive.driver_career:new1"
                                                       : "f1_career_sw_progressive.driver_career:{pc2-legacy-display}",
             "lewis_hamilton");
    c.group = kRealGroup;
    Pc1History fixture(c);
    ss::State old;
    std::string err;
    const bool initialized = ss::init(old, g_baseline, c.group, 7, &err);
    const auto *saved_team = old.team("forceindia_26");
    check(initialized && saved_team != nullptr, "the independently seeded legacy market has a modern Force India slot");
    if (!initialized || !saved_team) {
        end();
        return;
    }
    old.career = c.id;
    old.year = 2026;
    old.season_index = 0;
    old.real = false;
    old.player = c.human;
    old.banner_news = old.next_news_id - 1;
    ss::NewsItem story;
    story.id = old.next_news_id++;
    story.year = old.year;
    story.to = "forceindia_26";
    story.kind = "staff";
    story.official = true;
    story.title_en = story.title = saved_team->name + " signs a director";
    story.body_en = story.body = "The director joins " + saved_team->name + ".";
    old.news.push_back(story);
    const auto copy = ss::dump_save(ss::to_json(old));
    g.files[storage_path(c.id)] = copy;
    g.career_data[c.id + "|" + kAddon] = copy;
    const int writes = g.data_sets;
    Pc1History::publish(fixture.historical);
    g.rounds = 20;
    c.load();
    c.enter_hub();
    g.frames(2.5);
    // A banner already handed to the renderer must not survive the pending snapshot.
    g_ov.banners.push_back({story});

    career::events::SeasonStart report{sizeof(report), 1, 2017, 0};
    g.hook("career.season.start", &report);
    g.frames(0.2);
    if (provisional) {
        c.reported_year = 2017;
        visit(c, g);
        check(pc1_mode(2017, true) && market_active() && !g_ov.waiting_year,
              "the current provisional lineup opens despite inaccessible legacy provisional data");
        check(std::none_of(g_state.news.begin(), g_state.news.end(), [&](const ss::NewsItem &item) {
                  return item.title == story.title;
              }),
              "temporary market never adopts legacy news under its reused ID");
        c.game_save();
        c.unload();
        check(g.files.at(storage_path(c.id)) == copy && g.career_data.at(c.id + "|" + kAddon) == copy &&
                  progressive_storage_writes(g, c) == 0 && g.data_sets == writes && g.seat_log.empty(),
              "both legacy copies stay byte-identical through temporary HQ, save and unload");
        end();
        return;
    }
    check(g_ov.display_year == 2017 && g_ov.waiting_lineup && g_ov.market_year_conflict && g_state.year == 2026,
          "a late owner report shows 2017 on hold while the saved market still belongs to 2026");
    check(g_ov.news.empty() && !g_ov.unread && g_ov.rumours.empty() && g_ov.deals.empty() &&
              !g_ov.seats_in_play && !g_ov.open_talks && !g_ov.done_deals && !g_ov.deadline,
          "the hold snapshot supplies no stories, sidebar badges, transfer activity or deadline");
    check_held_historical_grid(c, fixture.historical);
    check(g_ov.teams.empty() && g_ov.drivers.empty() && g_ov.standings.empty() &&
              g_ov.free_agents.empty() && g_ov.f2.empty() && g_ov.scout.empty() && g_ov.cards.empty() &&
              g_ov.team_cards.empty() && g_ov.history.empty() && g_ov.records.empty() && g_ov.awards.empty(),
          "the tabs, search and detail cards have no rows from the unresolved season");
    check(!g_ov.has_player && !g_ov.player_contract && !g_ov.future.on && g_ov.future.suitors.empty(),
          "the sidebar and player pages have no 2026 contract or team interest");
    check(g_ov.banners.empty() && g_ov.signings.empty() && g_ov.farewells.empty() && g_ov.strips.empty() &&
              g_ov.alerts.empty() && !g_ov.report.id && !g_ov.press_pending && !g_ov.awards_pending &&
              !g_ov.cover_pending && !g_ov.reveal_pending,
          "the hold suppresses notifications and full-screen overlays, including previously queued banners");
    check(!g_state.news.empty() && g_state.news.back().title == story.title, "the saved market retains its original story");
    g.set_career("other-slot", kRealGroup, 2018);
    g.hook("career.hub");
    g.frames(0.2);
    check(g_ov.display_year == 2017, "a late context from another slot cannot change this display");
    c.context();
    c.game_save();
    c.unload();
    check(g.files.at(storage_path(c.id)) == copy && g.career_data.at(c.id + "|" + kAddon) == copy &&
              progressive_storage_writes(g, c) == 0 && g.data_sets == writes && g.seat_log.empty(),
          "the legacy copies stay byte-identical through pending HQ, save and unload");

    c.reported_year = 2017;
    c.load();
    c.enter_hub();
    g.frames(2.5);
    check(g_ov.display_year == 2017 && g_ov.waiting_lineup && g_ov.team_cards.empty() && g_ov.news.empty() && g_state.year == 2026,
          "reopening remains on hold after reading 2017 from career context");
    check_held_historical_grid(c, fixture.historical);
    c.unload();
    end();
}

void progressive_existing_lineup_hold(::fake::Game &g, const json::Value &baseline)
{
    begin("Progressive display: existing 2017 career with a player in a chosen team");
    Career c(g, baseline, "f1_career_2026", "driver_career_sw_progressive:0123456789abcdef", "lewis_hamilton");
    c.group = kRealGroup;
    Pc1History fixture(c);
    c.reported_year = 2017;
    g.rounds = 20;
    auto rows = fixture.historical;
    const auto original = std::find_if(rows.begin(), rows.end(), [](const Pc1Row &r) { return r.seat.human; });
    const auto chosen = std::find_if(rows.begin(), rows.end(), [&](const Pc1Row &r) {
        return c.team_of_stat(r.seat.team) == "mclaren_26";
    });
    check(original != rows.end() && chosen != rows.end(), "the fixture has a player seat and a chosen McLaren seat");
    if (original == rows.end() || chosen == rows.end()) {
        end();
        return;
    }
    original->seat.human = false;
    chosen->seat.human = true;
    chosen->seat.driver = 19000;
    chosen->look = -1;
    Pc1History::publish(rows);
    const int writes = g.data_sets;
    c.load();
    c.enter_hub();
    g.frames(2.5);
    check(g_ov.display_year == 2017 && g_ov.waiting_lineup && !g_ov.market_year_conflict && !market_active(),
          "the chosen team lineup remains held with the historical season");
    check_held_historical_grid(c, rows);
    check(g_ov.news.empty() && g_ov.rumours.empty() && g_ov.standings.empty() && !g_ov.player_contract &&
              !g_ov.report.id && g_ov.banners.empty(),
          "the live lineup supplies no synthetic market content");
    c.game_save();
    c.unload();
    check(!pc1_has_save(g, c.id) && g.data_sets == writes && g.seat_log.empty(),
          "the existing career's live lineup issues no save data or seat writes");
    end();
}

void progressive_custom_player_grid(::fake::Game &g, const json::Value &baseline)
{
    begin("PC2: the core confirms the custom player's seat while every AI seat must match");
    Career c(g, baseline, "f1_career_2026", "driver_career_sw_progressive:fedcba9876543210", "lewis_hamilton");
    c.group = kRealGroup;
    c.reported_year = 2017;
    Pc1History fixture(c);
    g.rounds = 20;
    auto live = fixture.historical;
    const auto human = std::find_if(live.begin(), live.end(), [](const Pc1Row &r) { return r.seat.human; });
    check(human != live.end(), "the fixture has a player seat in its historical team");
    if (human == live.end()) {
        end();
        return;
    }
    const auto ai = std::find_if(live.begin(), live.end(), [](const Pc1Row &r) { return !r.seat.human; });
    const uint32_t team_key = human->seat.team << 16;
    const uint32_t player_stat = ai->seat.driver; // keep the same stat as an AI while using the custom key domain
    const uint32_t player_key = (player_stat << 16) | 1u;
    const int seated_look = ai->look;
    human->seat.driver = player_stat;
    human->look = -1;
    auto publish = [&](uint32_t domain) {
        Pc1History::publish(live);
        const size_t offset = static_cast<size_t>(human - live.begin()) * rows::kSize + rows::kDriver;
        ::fake::put32(::fake::rows, offset, (player_stat << 16) | domain);
    };
    publish(1);
    const int writes = g.data_sets;
    c.load();
    c.enter_hub();
    g.frames(2.5);
    pc1_check_pending(g, c, "stale core player identity");

    ::fake::career_state.player_driver = player_key;
    ::fake::career_state.player_team = team_key + (1u << 16);
    visit(c, g);
    c.game_save();
    pc1_check_pending(g, c, "correct custom driver but incorrect core team");

    ::fake::career_state.player_team = team_key;
    ::fake::career_state.player_driver = (player_stat << 16) | 5u;
    publish(5);
    visit(c, g);
    c.game_save();
    pc1_check_pending(g, c, "matching core and row in an unsupported domain");

    ::fake::career_state.player_driver = player_key;
    ai->look = -1;
    publish(1);
    visit(c, g);
    c.game_save();
    pc1_check_pending(g, c, "confirmed custom player with an unresolved AI look");
    check(g.data_sets == writes, "the rejected custom player grids issue no addon save writes");

    ai->look = seated_look;
    publish(1);
    visit(c, g);
    check(pc1_mode(2017, true) && market_active() && g_state.player == "player" &&
              g_state.player_team == c.team_of_stat(human->seat.team),
          "the verified custom player opens the 2017 market using his own identity and team");
    check(g_ov.player_contract == -1,
          "the historical custom player has no contract expiry without a known source");
    pc1_check_save(g, c.id, "verified custom player grid", 2017, true);
    check(g.seat_log.empty(), "readiness and historical market setup do not change the game's entrant rows");

    const auto saved_standings = g.ops_t.standings;
    std::vector<uint32_t> order{ai->seat.driver, human->seat.driver};
    for (const auto &row : live)
        if (&row != &*ai && &row != &*human)
            order.push_back(row.seat.driver);
    ::fake::add_round(order);
    ::fake::put32(::fake::records.back(), 0x10, player_key);
    ::fake::put32(::fake::sessions.back(), 0x20, 15);
    ::fake::publish_standings();
    career::Standings sdk;
    sdk.rounds = 1;
    g_standings_json = R"({"season":0,"rounds":1,"drivers":[)";
    for (size_t i = 0; i < order.size(); ++i) {
        const int position = static_cast<int>(i + 1);
        const int points = position == 1 ? 25 : position == 2 ? 18 : 0;
        sdk.drivers.push_back({order[i], position, points, {{points, {{16, position, 0}}}}});
        g_standings_json += std::string(i ? "," : "") + R"({"driver":)" + std::to_string(order[i]) +
            R"(,"position":)" + std::to_string(position) + R"(,"points":)" + std::to_string(points) +
            R"(,"rounds":[{"points":)" + std::to_string(points) + R"(,"finishes":[{"session":16,"position":)" +
            std::to_string(position) + "}]}]}";
    }
    g_standings_json += "]}";
    g.ops_t.standings = provide_standings;

    // A different session can't supply full keys to the SDK classification.
    std::string reason;
    std::vector<game_data::Round> api_rounds;
    check(game_data::read_results_api(api_rounds, reason, sdk) == 1 && api_rounds.size() == 1 &&
              std::none_of(api_rounds.front().begin(), api_rounds.front().end(),
                           [](const game_data::Finish &f) { return f.driver_key_known; }),
          "matching positions and stats in another session do not establish the driver keys");
    const int results_before = g_state.results_read;
    const auto keys_before = g_state.result_keys;
    ++g.round;
    visit(c, g);
    const auto pending = g_state.incoming.find(1);
    check(pending == g_state.incoming.end() && g_state.results_read == results_before &&
              g_state.result_keys == keys_before && g_state.counted_as(1) == '-' && g_state.round == 0,
          "Team HQ leaves an ambiguous completed round available for retry without simulating it");

    ::fake::put32(::fake::sessions.back(), 0x20, 16);
    check(game_data::read_results_api(api_rounds, reason, sdk) == 1 && api_rounds.size() == 1 &&
              api_rounds.front().size() == order.size() && api_rounds.front()[0].driver_key_known &&
              api_rounds.front()[0].driver_key == (ai->seat.driver << 16) &&
              api_rounds.front()[1].driver_key_known && api_rounds.front()[1].driver_key == player_key,
          "the same season, round, and GP session distinguish the SDK rows sharing a stat");
    visit(c, g);
    const auto *player = g_state.driver("player");
    const auto *rival = g_state.driver(ai->driver);
    check(g_state.round == 1 && player && player->points == 18 && rival && rival->points == 25,
          "the completed race credits the custom-domain player second and the stat-sharing AI first");
    g.ops_t.standings = saved_standings;
    c.unload();
    end();
}

void progressive_malformed_save(::fake::Game &g, const json::Value &baseline)
{
    begin("PC2: a matching historical grid leaves malformed existing save copies untouched");
    Career c(g, baseline, "f1_career_2026", "f1_career_sw_progressive.driver_career:{pc2-malformed}", "lewis_hamilton");
    c.group = kRealGroup;
    c.reported_year = 2017;
    Pc1History fixture(c);
    Pc1History::publish(fixture.historical);
    g.rounds = 20;

    const auto path = storage_path(c.id);
    const auto key = c.id + "|" + kAddon;
    const std::string malformed_file = "{\"career\":";
    const auto malformed_core = json::dump(json::Value::object({{"career", c.id}, {"group", c.group},
                                                                {"year", "2017"}, {"real", true}, {"season_index", 0}}));
    g.files[path] = malformed_file;
    g.career_data[key] = malformed_core;
    const int writes = g.data_sets;
    c.load();
    c.enter_hub();
    g.frames(2.5);
    c.game_save();
    check(g_state.season_index < 0 && g_state.round == 0 && g_ov.waiting_lineup,
          "the reported year and matching grid do not start a replacement for the malformed market");
    c.unload();

    const auto file = g.files.find(path);
    const auto core = g.career_data.find(key);
    check(file != g.files.end() && core != g.career_data.end() && file->second == malformed_file &&
              core->second == malformed_core && progressive_storage_writes(g, c) == 0 && g.data_sets == writes &&
              g.seat_log.empty(),
          "HQ, profile save, and unload preserve both malformed byte strings without issuing save or seat writes");
    end();
}

void progressive_profile_save_rechecks_lineup(::fake::Game &g, const json::Value &baseline)
{
    begin("PC2: an active profile save rechecks the lineup within the same weekend");
    Career c(g, baseline, "f1_career_2026", "f1_career_sw_progressive.driver_career:{pc2-profile-save}", "lewis_hamilton");
    c.group = kRealGroup;
    c.reported_year = 2017;
    Pc1History fixture(c);
    Pc1History::publish(fixture.historical);
    g.rounds = 20;
    c.load();
    c.enter_hub();
    g.frames(2.5);
    const auto path = storage_path(c.id);
    const auto key = c.id + "|" + kAddon;
    const bool initialized = pc1_mode(2017, true) && g.files.count(path) && g.career_data.count(key);
    check(initialized, "the initial HQ verifies the 2017 grid and writes both profile copies");
    if (!initialized) {
        c.unload();
        end();
        return;
    }

    // Stage a persisted field directly so a dirty profile save exercises the lineup check.
    const auto opened_revision = g_state.revision;
    g_state.banner_news += 1000;
    g_lock.touch();
    c.game_save();
    check(g_state.revision == opened_revision + 1 &&
              json::parse(g.files.at(path))["banner_news"].as_int() == g_state.banner_news,
          "a dirty profile writes while the verified lineup still matches");

    const auto file_before = g.files.at(path);
    const auto core_before = g.career_data.at(key);
    const auto revision = g_state.revision;
    const int storage_writes = progressive_storage_writes(g, c);
    const int career_writes = g.data_sets;
    const int round = g.round;
    g_state.banner_news += 1000;
    g_lock.touch();
    auto stale = fixture.historical;
    stale.back().look = -1;
    Pc1History::publish(stale);
    c.game_save();
    check(g.round == round && g_state.revision == revision &&
              json::parse(file_before)["banner_news"].as_int() != g_state.banner_news,
          "a changed lineup blocks the dirty profile before any HQ revisit or change of round");
    c.unload();
    check(g.files.at(path) == file_before && g.career_data.at(key) == core_before &&
              progressive_storage_writes(g, c) == storage_writes && g.data_sets == career_writes && g.seat_log.empty(),
          "the two verified save copies survive both the blocked profile save and unload byte for byte");
    end();
}
