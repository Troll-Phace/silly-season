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
                std::string name, code;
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
    return g_loaded && g_state.season_index == 0 && g_state.year == year && g_state.real == real && g_real_now == real &&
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
    check(g_ov.display_year == 2017, "the owner's late year independently updates the display");
    pc1_check_pending(g, c, "owner year with the temporary grid");
    check(progressive_storage_writes(g, c) == 0 && g.data_sets == writes, "all pending visits and save hooks issue zero writes");

    Pc1History::publish(fixture.historical);
    visit(c, g);
    check(pc1_mode(2017, true), "the year and exact grid initialize the 2017 history market");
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

void progressive_legacy_display(::fake::Game &g, const json::Value &baseline)
{
    begin("Progressive display: historical branding over a legacy 2026 market copy");
    Career c(g, baseline, "f1_career_2026", "f1_career_sw_progressive.driver_career:{pc2-legacy-display}", "lewis_hamilton");
    c.group = kRealGroup;
    Pc1History fixture(c);
    teams::Identity identity;
    identity.names.title = Text::literal("Force India");
    identity.names.code = "FOR";
    identity.colours.menu = Colour("#F596C8");
    g.registry.stock(teams::identities, "pc1_force", identity);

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

    career::events::SeasonStart report{sizeof(report), 1, 2017, 0};
    g.hook("career.season.start", &report);
    g.frames(0.2);
    check(g_ov.display_year == 2017 && g_state.year == 2026,
          "a late owner report updates historical branding while the saved market remains 2026");

    const auto *card = g_ov.team_card("forceindia_26");
    const auto *sauber = g_ov.team_card("sauber_26");
    check(card && card->name == "Force India" && card->code == "FOR" && card->col == 0xF596C8,
          "the F7 card shows Force India's historical name, code and effective era colour");
    check(sauber && sauber->name == "Sauber" && sauber->code == "SAU" && sauber->col == 0x808080,
          "Sauber's absent effective identity uses a neutral badge colour");
    check(!g_ov.banners.empty() && g_ov.banners.back().title == "Force India signs a director" &&
              g_ov.banners.back().body == "The director joins Force India." && g_state.news.back().title == story.title,
          "banner uses the display identity while preserving the saved story: " +
              (g_ov.banners.empty() ? std::string("(no banner)") : g_ov.banners.back().title + " / " + g_ov.banners.back().body) +
              " / saved: " + (g_state.news.empty() ? std::string("(none)") : g_state.news.back().title));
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
    card = g_ov.team_card("forceindia_26");
    check(g_ov.display_year == 2017 && card && card->name == "Force India" && g_state.year == 2026,
          "reopening the saved 2026 market gets its 2017 team card from career context");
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
