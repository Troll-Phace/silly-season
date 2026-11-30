// Synthetic Progressive grid sequences for plugin_test.cpp. The catalog and look IDs are original test data.
#pragma once

struct Pc1Row {
    Career::Seat seat;
    std::string driver;
    int look;
};

struct Pc1History {
    std::vector<Pc1Row> initial, historical;

    explicit Pc1History(const Career &c)
    {
        g_real = json::Value::object({});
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
            g_real_slots[static_cast<int>(seat.team)] = team;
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

        // Seed the history loader's in-memory data. All career input and effects still go through the fake API.
        for (int year : {2017, 2018, 2026}) {
            json::Array teams;
            const auto &grid = year == 2026 ? initial : historical;
            for (const auto &[slot, team] : g_real_slots) {
                json::Array drivers;
                for (const Pc1Row &row : grid)
                    if (row.seat.team == static_cast<uint32_t>(slot)) {
                        const int look = row.look + (year == 2018 ? 1000 : 0);
                        drivers.push_back(json::Value::object({{"driver", row.driver}, {"position", row.seat.seat},
                                                               {"look", json::Value::object({{"stat_id", look}})}}));
                    }
                if (drivers.empty())
                    continue;
                std::string name, code;
                if (year != 2026 && team == "forceindia_26") {
                    name = "Force India";
                    code = "FIN";
                }
                if (year != 2026 && team == "sauber_26") {
                    name = "Sauber";
                    code = "SAU";
                }
                teams.push_back(json::Value::object({{"slot", slot}, {"name", name}, {"code", code},
                                                      {"team_ref", team == "forceindia_26" ? "game/pc1_force" : ""},
                                                      {"drivers", json::Value(std::move(drivers))}}));
            }
            g_real["seasons"][std::to_string(year)]["teams"] = std::move(teams);
        }
        json::Array pool;
        for (const Pc1Row &row : historical)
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

void progressive_pc1(::fake::Game &g, const json::Value &baseline, bool oracle)
{
    begin("PC1: a temporary 2026 grid before the career owner's 2017 grid");
    Career a(g, baseline, "f1_career_2026", "f1_career_sw_progressive.driver_career:{pc1-delayed}", "lewis_hamilton");
    a.group = kRealGroup;
    Pc1History fixture(a);
    teams::Identity identity;
    identity.names.title = Text::literal("Force India");
    identity.names.code = "FOR";
    identity.colours.menu = Colour("#F596C8");
    g.registry.stock(teams::identities, "pc1_force", identity);
    const auto default_matches = std::count_if(fixture.initial.begin(), fixture.initial.end(), [](const Pc1Row &row) {
        return g_real_looks[2026].count(static_cast<uint32_t>(row.look)) != 0;
    });
    check(fixture.initial.size() == 22 && fixture.historical.size() == 20 && default_matches == 21,
          "fixture has 21 matching looks on the 22-car default grid and 20 on the 2017 grid");
    Pc1History::publish(fixture.initial);
    a.load();
    a.enter_hub();
    g.frames(2.5);
    check(g_grid_read_now && g_last_seats_owner == rows_owner() && g_last_seats.size() == 22,
          "the first HQ reads the temporary 22-car grid under the active career");
    a.game_save();
    if (oracle) {
        pc1_check_pending(g, a, "temporary default grid");
    } else {
        check(pc1_mode(2026, false), "temporary grid starts the 2026 normal market and F7 panel");
        pc1_check_save(g, a.id, "temporary default grid", 2026, false);
    }

    check(g_ov.waiting_year, "an unreported year hides the provisional 2026 branding");
    career::events::SeasonStart report{sizeof(report), 1, 2017, 0};
    g.hook("career.season.start", &report);
    g.frames(0.2);
    check(g_ov.display_year == 2017 && !g_ov.waiting_year && g_state.year == 2026,
          "the owner's late report refreshes F7 at this HQ without restarting the market");

    // 2017 is the scenario's ground truth. There is no owner-ready signal in the production callback contract.
    Pc1History::publish(fixture.historical);
    g.rounds = 20;
    visit(a, g);
    check(g_grid_read_now && g_last_seats_owner == rows_owner() && g_last_seats.size() == 20,
          "the second HQ reads the owner's 20-car grid under the same career");
    pc1_check_grid(a, fixture.historical, "late 2017 grid");
    a.game_save();
    const int delayed_year = oracle ? 2017 : 2026;
    check(pc1_mode(delayed_year, oracle),
          oracle ? "late 2017 starts history mode and F7 in 2017" : "late grid leaves the market and F7 in 2026 normal mode");
    pc1_check_save(g, a.id, "late 2017 grid", delayed_year, oracle);
    check(g.seat_log.empty(), "no game seat writes during the two opening visits");
    a.unload();
    end();

    begin("PC1: another career sees missing, partial, ambiguous and reordered 2017 rows");
    const std::string original_copy = g.files.count(storage_path(a.id)) ? g.files.at(storage_path(a.id)) : "";
    Career b(g, baseline, "f1_career_2026", "f1_career_sw_progressive.driver_career:{pc1-control}", "lewis_hamilton");
    b.group = kRealGroup;
    g.rounds = 20;
    Pc1History::publish({});
    b.load();
    b.enter_hub();
    g.frames(2.5);
    check(!g_grid_read_now, "missing rows can't be read for the second career");
    pc1_check_pending(g, b, "missing rows after career switch");

    auto rows = fixture.historical;
    for (size_t i = 5; i < rows.size(); ++i)
        rows[i].look = -1;
    Pc1History::publish(rows);
    visit(b, g);
    pc1_check_pending(g, b, "five matching looks");

    rows = fixture.historical;
    for (size_t i = rows.size() / 2; i < rows.size(); ++i)
        rows[i].look += 1000;
    Pc1History::publish(rows);
    visit(b, g);
    pc1_check_pending(g, b, "ten looks each from 2017 and 2018");

    b.reported_year = 2017;
    rows = fixture.historical;
    std::reverse(rows.begin(), rows.end());
    Pc1History::publish(rows);
    visit(b, g);
    check(pc1_mode(2017, true), "the full 2017 grid initializes history mode in reverse row order");
    pc1_check_grid(b, fixture.historical, "reordered 2017 grid");
    const UiTeam *force_india = nullptr, *sauber = nullptr;
    for (const UiTeam &team : g_ov.teams) {
        if (team.id == "forceindia_26")
            force_india = &team;
        if (team.id == "sauber_26")
            sauber = &team;
    }
    check(force_india && force_india->name == "Force India" && force_india->code == "FOR" &&
              sauber && sauber->name == "Sauber" && sauber->code == "SAU",
          "the confirmed control shows historical names and codes on F7");
    check(force_india && force_india->col == 0xF596C8 && sauber && sauber->col == 0x808080,
          "the badge takes its effective era colour and a missing identity gets a neutral colour");
    pc1_check_save(g, b.id, "reordered 2017 grid", 2017, true);
    check(!original_copy.empty() && g.files.at(storage_path(a.id)) == original_copy,
          "saving the 2017 career leaves the first career's saved copy intact");
    b.unload();
    end();

    begin("PC1: reopen the first career with its 2017 rows already live");
    Pc1History::publish(fixture.historical);
    a.reported_year = 2017;
    a.load();
    a.enter_hub();
    g.frames(2.5);
    check(g_state.career == a.id && pc1_mode(delayed_year, oracle),
          oracle ? "the reopened career reads 2017 in history mode" : "the reopened career keeps 2026 in normal mode");
    const auto *card = g_ov.team_card("forceindia_26");
    check(g_ov.display_year == 2017 && card && card->name == "Force India" && card->code == "FOR" && card->col == 0xF596C8,
          "reloading the saved 2026 market gets its 2017 team card from the career context alone");
    pc1_check_grid(a, fixture.historical, "reopened 2017 grid");
    pc1_check_save(g, a.id, "after reload", delayed_year, oracle);
    const std::string saved_name = g_state.team("forceindia_26")->name;
    ss::NewsItem story;
    story.id = g_state.next_news_id++;
    story.year = g_state.year;
    story.to = "forceindia_26";
    story.kind = "staff";
    story.official = true;
    story.title = saved_name + " signs a director";
    story.body = "The director joins " + saved_name + ".";
    g_state.news.push_back(story);
    g_state.banner_news = story.id - 1;
    update_overlay(settings());
    check(!g_ov.banners.empty() && g_ov.banners.back().title == "Force India signs a director" &&
              g_ov.banners.back().body == "The director joins Force India." && g_state.news.back().title == story.title,
          "banner copy uses the display identity and the stored story retains its original text");
    g.set_career("other-slot", kRealGroup, 2018);
    g.hook("career.hub");
    g.frames(0.2);
    check(g_ov.display_year == 2017, "a late context from another slot cannot change this display");
    a.unload();
    b.reported_year = 2018;
    b.load();
    b.enter_hub();
    g.frames(0.2);
    check(g_ov.display_year == 2018 && !g_ov.waiting_year && g_state.year == 2017,
          "switching to a different reported year uses the new slot, independently of its saved market");
    b.unload();
    end();
}
