// A synthetic completed 2017 weekend and the legacy market copies stored under its permanent slot.
#pragma once

void progressive_legacy_recovery(::fake::Game &g, const json::Value &baseline)
{
    begin("PC3: recover a 2017 market saved as 2026 without replaying a sprint weekend");
    Career c(g, baseline, "f1_career_2026", "driver_career_sw_progressive:3cc3000000000001", "lewis_hamilton");
    c.group = kRealGroup;
    c.reported_year = 2017;
    Pc1History fixture(c);
    // Two AI drivers trade teams in 2018. The recovered forecast must name their
    // actual destinations even though neither move belongs in the 2017 news yet.
    auto &future_teams = *g_real["seasons"]["2018"]["teams"].if_array();
    std::vector<json::Value *> future_seats;
    std::vector<std::string> future_destinations;
    for (auto &team : future_teams) {
        if (team["drivers"].size() != 2)
            continue;
        auto &seat = team["drivers"][1];
        if (seat["driver"].as_string() == c.human)
            continue;
        future_seats.push_back(&seat);
        future_destinations.push_back(g_real_slots.at(static_cast<int>(team["slot"].as_int())));
        if (future_seats.size() == 2)
            break;
    }
    std::swap(*future_seats.at(0), *future_seats.at(1));
    const std::string future_signing((*future_seats[0])["driver"].as_string());
    Pc1History::publish(fixture.historical);
    g.rounds = 20;
    ::fake::set_calendar(std::vector<uint8_t>(g.rounds, 0));
    const auto original_standings = g.ops_t.standings;
    const bool original_midseason = settings().midseason;
    const bool original_protection = settings().protect_teammate;
    g.ops_t.standings = nullptr;
    g.toggle("midseason", false);
    g.toggle("protect_teammate", true);
    auto reset_inputs = [&] {
        g.ops_t.standings = original_standings;
        g.toggle("midseason", original_midseason);
        g.toggle("protect_teammate", original_protection);
        ::fake::set_calendar({});
    };

    const auto path = storage_path(c.id), key = c.id + "|" + kAddon;
    auto open = [&] {
        c.load();
        c.enter_hub();
        g.frames(2.5);
    };
    auto save_copies = [&](const json::Value &value) {
        std::string text = ss::dump_save(value);
        g.files[path] = g.career_data[key] = text;
        return text;
    };
    open();
    check(market_active() && g_state.year == 2017 && g_state.round == 0,
          "the reference career opens before any result is published");

    constexpr uint32_t sprint = 99, gp = 15;
    constexpr size_t session_size = 0xa0;
    std::array<uint8_t, 2 * session_size> completed{};
    std::array<uint8_t, session_size> upcoming{};
    const auto raced_rows = ::fake::rows; // a separate entry list captured for the completed GP
    // Fake calendar entries take pointers into these local session bytes until the fixture closes.
    auto &weekend = ::fake::calendar_weekends.front();
    auto mark32 = [](auto &array, size_t offset, uint32_t value) {
        std::memcpy(array.data() + offset, &value, sizeof value);
    };
    auto mark_pointer = [](auto &array, size_t offset, const void *pointer) {
        const uintptr_t value = reinterpret_cast<uintptr_t>(pointer);
        std::memcpy(array.data() + offset, &value, sizeof value);
    };
    mark32(weekend, 0x238, 1);
    mark32(weekend, 0x23c, 1);
    mark_pointer(weekend, 0x220, completed.data());
    mark_pointer(weekend, 0x228, completed.data() + completed.size());
    mark32(completed, 0x08, sprint);
    mark32(completed, 0x10, 1);
    mark32(completed, session_size + 0x08, gp);
    mark32(completed, session_size + 0x10, 1);
    mark_pointer(completed, session_size + 0x20, raced_rows.data());
    mark_pointer(completed, session_size + 0x28, raced_rows.data() + raced_rows.size());
    auto publish_unstarted = [&](size_t round_index) {
        auto &active = ::fake::calendar_weekends[round_index];
        mark32(upcoming, 0x08, gp);
        mark_pointer(active, 0x220, upcoming.data());
        mark_pointer(active, 0x228, upcoming.data() + upcoming.size());
    };
    publish_unstarted(1);

    auto order = race_order(c);
    const auto human = std::find(order.begin(), order.end(), g.driver_stats.at(c.human));
    if (human == order.end() || order.size() < 2) {
        check(false, "the reference classification includes the player and teammate");
        c.unload();
        reset_inputs();
        end();
        return;
    }
    std::iter_swap(order.begin(), human);
    auto publish_awards = [&](uint32_t race_session, const std::vector<uint32_t> &classification, bool second_gp = false) {
        json::Array drivers;
        for (size_t i = 0; i < classification.size(); ++i) {
            const auto stat = static_cast<int64_t>(classification[i]);
            const int position = static_cast<int>(i) + 1;
            const int points = i == 0 ? 33 : (i == 1 ? 25 : 0);
            json::Array finishes{
                json::Value::object({{"session", static_cast<int64_t>(race_session)}, {"position", position}}),
                json::Value::object({{"session", static_cast<int64_t>(sprint)}, {"position", position}})};
            json::Array rounds{json::Value::object({{"points", points}, {"finishes", std::move(finishes)}})};
            const int next_points = second_gp ? (i == 0 ? 25 : (i == 1 ? 18 : 0)) : 0;
            if (second_gp) {
                const auto finish = json::Value::object({{"session", static_cast<int64_t>(gp)}, {"position", position}});
                rounds.push_back(json::Value::object({{"points", next_points}, {"finishes", json::Value::array({finish})}}));
            }
            drivers.push_back(json::Value::object({{"driver", stat}, {"position", position},
                                                  {"points", points + next_points}, {"rounds", std::move(rounds)}}));
        }
        g_standings_json = json::dump(
            json::Value::object({{"season", 0}, {"rounds", second_gp ? 2 : 1}, {"drivers", std::move(drivers)}}));
        g.ops_t.standings = provide_standings;
    };
    publish_awards(gp, order);
    g.round = 2;
    ::fake::put32(::fake::season, 0x2a0, 1);
    visit(c, g);
    c.game_save();
    c.unload();
    const auto reference_points = g_state.championship.points.find(c.human);
    const bool counted = g_state.round == 1 && g_state.results_read == 1 && g_state.counted_as(1) == 't' &&
                         g_state.result_keys.size() == 1 && g_state.result_keys.front() != 0 &&
                         player_starts() == 1 && reference_points != g_state.championship.points.end() &&
                         reference_points->second == 33 &&
                         g.files.count(path) && g.career_data.count(key);
    check(counted, "the reference market counted one classified GP and saved the player's 25 GP plus 8 sprint points");
    if (!counted) {
        reset_inputs();
        end();
        return;
    }

    ss::State legacy = g_state;
    const auto next_grid = legacy.real_next;
    const auto historical_force = legacy.team("forceindia_26")->name;
    legacy.year = 2026;
    legacy.real = false;
    legacy.historical_lineup_round = 0;
    legacy.real_moves.clear();
    legacy.real_changes.clear();
    legacy.real_next.clear();
    auto &force = *legacy.team("forceindia_26");
    force.name = "Modern Force India slot";
    force.code = "MOD";
    const std::string historical_driver = force.seats[1];
    auto &outdated_driver = *legacy.driver("lando_norris");
    force.seats[1] = outdated_driver.id;
    outdated_driver.team = force.id;
    outdated_driver.seat = 1;
    legacy.driver(historical_driver)->team.clear();
    legacy.driver(historical_driver)->seat = -1;
    ss::Deal future;
    future.id = legacy.next_deal_id++;
    future.driver = outdated_driver.id;
    future.team = force.id;
    future.kind = "renewal";
    future.year = 2027;
    future.until = 2028;
    legacy.deals.push_back(future);
    legacy.next_grid[force.id] = force.seats;
    legacy.preview_year = 2026;
    legacy.f2_table = {"victor_martins", "jak_crawford"};
    legacy.f2_reported = 1;
    legacy.history.push_back({2016, 10, c.human, {}, legacy.player_team, "transfer"});
    ss::NewsItem story;
    story.id = legacy.next_news_id++;
    story.year = 2016;
    story.round = 10;
    story.kind = "summary";
    story.title_en = "A completed season in the record";
    story.body_en = "Earlier career news survives recovery.";
    story.shown = true;
    legacy.news.push_back(story);
    legacy.seen_news = legacy.banner_news = story.id;
    const json::Value source = ss::to_json(legacy);
    const std::string original = save_copies(source);

    auto unchanged_while_held = [&](const char *stage) {
        const auto files = g.files, data = g.career_data;
        const auto writes = g.writes;
        const auto data_sets = g.data_sets, removals = g.removes, needs = g.needs;
        const auto seat_actions = g.seat_log.size();
        const auto ratings = g.ratings;
        open();
        c.game_save();
        visit(c, g);
        const bool held = !market_active();
        c.unload();
        check(held && g.files == files && g.career_data == data &&
                  g.writes == writes && g.data_sets == data_sets && g.removes == removals && g.needs == needs &&
                  g.seat_log.size() == seat_actions && g.ratings == ratings,
              std::string(stage) + " preserves both copies and issues zero persistent mutations");
        // Isolate each negative case even if a regression writes bad data.
        g.files = files;
        g.career_data = data;
    };

    c.reported_year = 0;
    unchanged_while_held("an absent owner year");
    c.reported_year = 2017;
    g.round_known = false;
    unchanged_while_held("an unavailable weekend");
    g.round_known = true;
    ::fake::putp(::fake::weekends, sizeof(uintptr_t), nullptr);
    unchanged_while_held("an absent active weekend in a readable calendar");
    ::fake::putp(::fake::weekends, sizeof(uintptr_t), ::fake::calendar_weekends[1].data());
    mark_pointer(::fake::calendar_weekends[1], 0x228, upcoming.data() + upcoming.size() - 1);
    unchanged_while_held("an active weekend with a truncated sessions list");
    publish_unstarted(1);
    Pc1History::publish(fixture.initial);
    unchanged_while_held("the owner year with a temporary modern field");
    Pc1History::publish(fixture.historical);
    const auto correct_player = ::fake::career_state.player_driver;
    ::fake::career_state.player_driver = order.back() << 16;
    unchanged_while_held("a conflicting core player identity");
    ::fake::career_state.player_driver = correct_player;
    mark32(completed, session_size + 0x10, 0);
    unchanged_while_held("an unfinished GP with classified sprint results");
    mark32(completed, session_size + 0x10, 1);
    auto wrong_result = order;
    std::swap(wrong_result[0], wrong_result[1]);
    publish_awards(gp, wrong_result);
    unchanged_while_held("a different completed GP classification");
    publish_awards(gp, order);

    json::Value unsafe = source;
    unsafe["midseason_moves"] = 1;
    save_copies(unsafe);
    unchanged_while_held("a prior market replacement");
    unsafe = source;
    unsafe["results_read"] = "1";
    save_copies(unsafe);
    unchanged_while_held("a saved result count with the wrong JSON type");
    unsafe = source;
    unsafe["championship"]["points"][c.human] = 25;
    save_copies(unsafe);
    unchanged_while_held("a championship score missing the awarded sprint points");
    unsafe = source;
    auto &positions = unsafe["championship"]["positions"];
    positions.erase(c.human);
    positions["unclassified_driver"] = source["championship"]["positions"][c.human];
    save_copies(unsafe);
    unchanged_while_held("a full-size positions table that ranks a different driver");
    unsafe = source;
    const auto &constructors = source["championship"]["constructors"];
    unsafe["championship"]["constructors"][legacy.player_team] = constructors[legacy.player_team].as_int() + 8;
    save_copies(unsafe);
    unchanged_while_held("a championship constructor score inconsistent with the recorded seats");
    unsafe = source;
    unsafe["championship"]["seats"][0][c.human] = "forceindia_26";
    save_copies(unsafe);
    unchanged_while_held("a saved race attributed to a different constructor than the GP entry list");
    save_copies(source);
    g.career_data[key] = "{\"career\":";
    unchanged_while_held("one malformed copy");
    unsafe = source;
    unsafe["season_index"] = 1;
    g.career_data[key] = ss::dump_save(unsafe);
    unchanged_while_held("two disagreeing copies at the same revision");
    g.career_data.erase(key);
    unchanged_while_held("one missing copy");
    save_copies(source);

    const json::Value next_season = g_real["seasons"]["2018"];
    auto &catalogue_teams = *g_real["seasons"]["2018"]["teams"].if_array();
    const auto active_team = std::find_if(catalogue_teams.begin(), catalogue_teams.end(), [](const json::Value &team) {
        return team["drivers"].size() == 2;
    });
    if (active_team != catalogue_teams.end()) {
        (*active_team)["drivers"][1]["driver"] = (*active_team)["drivers"][0]["driver"];
        unchanged_while_held("a duplicated driver in next year's catalogue");
        catalogue_teams.erase(active_team);
        unchanged_while_held("a missing team in next year's catalogue");
    }
    g_real["seasons"]["2018"] = next_season;

    const auto backup_path = path + ".pc3-original";
    g.fail_writes.insert(backup_path);
    unchanged_while_held("a failed backup write");
    g.fail_writes.erase(backup_path);

    const auto core_before_failure = g.data_sets;
    const auto file_writes_before_failure = progressive_storage_writes(g, c);
    const auto pretty_original = json::dump(json::parse(original), 2);
    g.career_data[key] = pretty_original;
    g.fail_data_set = true;
    open();
    c.game_save();
    const bool held_after_failure = !market_active();
    c.unload();
    check(held_after_failure && g.files.at(path) == original && g.career_data.at(key) == pretty_original &&
              progressive_storage_writes(g, c) >= file_writes_before_failure + 2 &&
              g.data_sets == core_before_failure && g.seat_log.empty(),
          "a failed attachment write rolls the storage copy back to the original bytes");
    g.fail_data_set = false;

    const auto storage_writes = progressive_storage_writes(g, c);
    const auto data_sets = g.data_sets;
    Pc1History::publish(fixture.initial);
    open();
    check(!market_active() && g_ov.waiting_year && g.files.at(path) == original &&
              g.career_data.at(key) == pretty_original && g.data_sets == data_sets,
          "the reopened career holds while Progressive is still publishing its grid");
    Pc1History::publish(fixture.historical);
    g.frames(2.5);
    auto recovered = [&] {
        return market_active() && !g_ov.waiting_year && g_state.year == 2017 && g_state.real &&
               g_ov.display_year == 2017 && g_state.career == c.id && g_state.season_index == 0 &&
               g_state.round == 1 && g_state.results_read == 1 && player_starts() == 1;
    };
    const auto checkpoint = g.files.at(path);
    const auto result = json::parse(checkpoint);
    check(result["year"].as_int() == 2017 && result["real"].as_bool() &&
              checkpoint == g.career_data.at(key) &&
              result["revision"].as_int() == source["revision"].as_int() + 1 &&
              progressive_storage_writes(g, c) == storage_writes + 1 && g.data_sets == data_sets + 1,
          "verified HQ writes one matching recovered revision with the corrected year and mode");
    const std::initializer_list<const char *> protected_fields{
        "career", "group", "player", "player_team", "season_index", "round", "rounds", "round_base",
        "results_read", "result_keys", "counted", "championship", "history", "news",
        "next_news_id", "seen_news", "banner_news", "f2_table", "f2_reported"};
    const std::initializer_list<const char *> protected_stats{"points", "starts", "wins", "podiums", "race_pos", "race_team"};
    for (const char *field : protected_fields)
        check(result[field] == source[field], std::string("recovery preserves ") + field);
    const auto &player = result["drivers"][c.human];
    for (const char *field : protected_stats)
        check(player[field] == source["drivers"][c.human][field], std::string("recovery preserves driver ") + field);
    auto preserves_record = [&](const json::Value &state) {
        return std::all_of(protected_fields.begin(), protected_fields.end(), [&](const char *field) {
            return state[field] == source[field];
        }) && std::all_of(protected_stats.begin(), protected_stats.end(), [&](const char *field) {
            return state["drivers"][c.human][field] == source["drivers"][c.human][field];
        }) && !settings().midseason && settings().protect_teammate;
    };

    g.frames(2.5); // after the recovery checkpoint, ordinary verified HQ resumes
    check(recovered(), "ordinary Team HQ opens the corrected market for the same permanent career");
    const auto *force_india = g_ov.team_card("forceindia_26");
    check(g_state.real_next == next_grid && g_state.team("forceindia_26")->name == historical_force &&
              force_india && force_india->name == "Force India" && !settings().midseason && settings().protect_teammate,
          "historical branding and the next season's grid return with the selected settings");
    check(g_state.next_grid.empty() && g_state.deals.empty(),
          "recovery discards the unannounced 2027 deal and modern projected grid");
    check(std::any_of(g_state.real_moves.begin(), g_state.real_moves.end(), [&](const ss::State::RealMove &move) {
        return move.driver == future_signing && move.from == future_destinations[1] && move.to == future_destinations[0];
    }), "the historical forecast restores the scheduled 2018 transfer");
    const auto standing = std::find_if(g_ov.standings.begin(), g_ov.standings.end(),
                                       [&](const UiStanding &row) { return row.id == c.human; });
    check(standing != g_ov.standings.end() && standing->points == 33,
          "the recovered overlay includes the sprint points");
    pc1_check_grid(c, fixture.historical, "recovered race grid");

    const auto stable = g.files.at(path);
    const auto stable_file_writes = progressive_storage_writes(g, c), stable_data_writes = g.data_sets;
    for (int load = 1; load <= 2; ++load) {
        c.game_save();
        c.unload();
        open();
        check(recovered() && g.files.at(path) == stable && g.career_data.at(key) == stable &&
                  progressive_storage_writes(g, c) == stable_file_writes && g.data_sets == stable_data_writes &&
                  preserves_record(json::parse(g.files.at(path))) && g.seat_log.empty(),
              "reload " + std::to_string(load) + " preserves the recovered revision without replay, news or seat writes");
    }
    c.unload();

    // Simulate stopping after the recovered file is committed but before the career attachment is replaced.
    g.files[path] = checkpoint;
    g.career_data[key] = pretty_original;
    const auto backup = g.files.find(backup_path);
    const auto saved_original = backup == g.files.end() ? json::Value{} : json::parse(backup->second);
    if (backup != g.files.end()) {
        const auto journal = backup->second;
        backup->second = "{}";
        unchanged_while_held("an interrupted recovery with a corrupt original backup");
        g.files[backup_path] = journal;
    }
    open();
    check(recovered() && g.files.at(path) == g.career_data.at(key) &&
              json::parse(g.files.at(path))["progressive_recovery_revision"] == result["progressive_recovery_revision"] &&
              g_state.next_news_id == legacy.next_news_id && g.seat_log.empty(),
          "reload completes an interrupted commit from the two original and recovered copies");
    check(saved_original["storage"].as_string() == original && saved_original["data"].as_string() == pretty_original,
          "recovery retains the exact original bytes from both stores after commit");

    mark32(::fake::calendar_weekends[1], 0x23c, 1);
    mark32(upcoming, 0x10, 1);
    mark_pointer(upcoming, 0x20, raced_rows.data());
    mark_pointer(upcoming, 0x28, raced_rows.data() + raced_rows.size());
    publish_awards(gp, order, true);
    g.round = 3;
    ::fake::put32(::fake::season, 0x2a0, 2);
    visit(c, g);
    c.game_save();
    const auto *active_player = g_state.driver(c.human);
    const auto resumed_points = g_state.championship.points.find(c.human);
    check(market_active() && g_state.round == 2 && g_state.results_read == 2 && active_player &&
              active_player->starts == 2 && resumed_points != g_state.championship.points.end() &&
              resumed_points->second == 58 &&
              g.files.at(path) == g.career_data.at(key) && g.seat_log.empty(),
          "the resumed market advances one new GP and adds 25 points to the preserved sprint-weekend total");
    c.unload();

    mark32(::fake::calendar_weekends[1], 0x23c, 0);
    mark32(upcoming, 0x10, 0);
    publish_awards(gp, order);
    g.round = 2;
    ::fake::put32(::fake::season, 0x2a0, 1);
    c.id = "driver_career_sw_progressive:3cc3000000000002";
    const auto mode_path = storage_path(c.id), mode_key = c.id + "|" + kAddon;
    json::Value mode_only = source;
    mode_only["career"] = c.id;
    mode_only["year"] = 2017;
    mode_only["preview_year"] = 2017;
    mode_only["deals"] = json::Array{};
    mode_only["next_grid"] = json::Value::object();
    g.files[mode_path] = g.career_data[mode_key] = ss::dump_save(mode_only);
    open();
    const auto mode_repaired = json::parse(g.files.at(mode_path));
    check(recovered() && mode_repaired["championship"] == source["championship"] &&
              mode_repaired["news"] == source["news"] && g.files.at(mode_path) == g.career_data.at(mode_key),
          "a legacy market with the correct year and wrong mode recovers without changing its points or news");
    c.unload();

    c.id = "driver_career_sw_progressive:3cc3000000000003";
    const auto modern_path = storage_path(c.id), modern_key = c.id + "|" + kAddon;
    ss::State modern;
    std::string error;
    if (ss::init(modern, g_baseline, c.group, 7, &error)) {
        modern.career = c.id;
        modern.rounds = g.rounds;
        modern.player = c.human;
        modern.player_team = modern.driver(c.human)->team;
        g.files[modern_path] = g.career_data[modern_key] = ss::dump_save(ss::to_json(modern));
        g.round = 1;
        ::fake::set_calendar({});
        ::fake::set_calendar(std::vector<uint8_t>(g.rounds, 0));
        publish_unstarted(0);
        ::fake::put32(::fake::season, 0x2a0, 0);
        g.ops_t.standings = nullptr;
        open();
        check(market_active() && g_state.year == 2017 && g_state.real && g_state.round == 0 &&
                  g_state.player == c.human && g_state.player_team == modern.player_team &&
                  g.files.at(modern_path) == g.career_data.at(modern_key) && g.seat_log.empty(),
              "a newly seeded 2026 market with its original stock roster recovers before the first GP");
        pc1_check_grid(c, fixture.historical, "recovered stock market");
        c.unload();
    } else {
        check(false, "the full 2026 market fixture initializes: " + error);
    }
    reset_inputs();
    end();
}
