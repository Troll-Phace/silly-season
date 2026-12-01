// Follow one durable market across the last provider-owned grid and the ordinary market.
#pragma once

namespace pc5_progression_fixture {

using SavePair = std::pair<std::string, std::string>;

SavePair save_copies(const ::fake::Game &game, const Career &career)
{
    const auto file = game.files.find(storage_path(career.id));
    const auto attachment = game.career_data.find(career.id + "|" + kAddon);
    return {file == game.files.end() ? "" : file->second,
            attachment == game.career_data.end() ? "" : attachment->second};
}

bool saved_market(const SavePair &copies, const Career &career, int year, int index, int round, int rounds, int handoff)
{
    ss::State saved;
    return !copies.first.empty() && copies.first == copies.second &&
           ss::from_json(saved, json::parse(copies.first)) && saved.career == career.id &&
           saved.year == year && saved.season_index == index && saved.round == round && saved.rounds == rounds &&
           saved.real == (handoff == 0) && saved.verified_handoff_year == handoff;
}

// Team HQ receives the cumulative award table for one season. GP positions still describe GP totals.
void publish_awards(int season, int rounds, const std::vector<uint32_t> &order, bool sprint)
{
    constexpr int points[] = {25, 18, 15, 12, 10, 8, 6, 4, 2, 1};
    json::Array drivers;
    for (size_t i = 0; i < order.size(); ++i) {
        const int gp = i < std::size(points) ? points[i] : 0;
        const int bonus = !sprint ? 0 : i == 0 ? 8 : i == 1 ? 7 : 0;
        const int position = static_cast<int>(i) + 1;
        json::Array weekends;
        for (int r = 0; r < rounds; ++r) {
            json::Array finishes{json::Value::object({{"session", 15}, {"position", position}})};
            if (sprint && r == 0)
                finishes.push_back(json::Value::object({{"session", 99}, {"position", position}}));
            weekends.push_back(json::Value::object({{"points", gp + (r == 0 ? bonus : 0)},
                                                     {"finishes", std::move(finishes)}}));
        }
        drivers.push_back(json::Value::object({{"driver", static_cast<int>(order[i])}, {"position", position},
                                               {"points", rounds * gp + bonus}, {"rounds", std::move(weekends)}}));
    }
    g_standings_json = json::dump(json::Value::object({{"season", season}, {"rounds", rounds}, {"drivers", std::move(drivers)}}));
}

std::vector<uint32_t> player_and_teammate_first(const std::vector<Pc1Row> &grid)
{
    const auto player = std::find_if(grid.begin(), grid.end(), [](const Pc1Row &r) { return r.seat.human; });
    const auto mate = std::find_if(grid.begin(), grid.end(), [&](const Pc1Row &r) {
        return !r.seat.human && r.seat.team == player->seat.team;
    });
    std::vector<uint32_t> order{player->seat.driver, mate->seat.driver};
    for (const Pc1Row &row : grid)
        if (row.seat.driver != order[0] && row.seat.driver != order[1])
            order.push_back(row.seat.driver);
    return order;
}

// The fake standings helper starts with a one-entry championship. Expose the current season
// at the same index as the SDK so the completed-weekend reader can corroborate the final GP.
void publish_season_index(int index)
{
    ::fake::season_list.assign((index + 1) * 0x10, 0);
    ::fake::putp(::fake::season_list, index * 0x10 + 8, ::fake::season.data());
    ::fake::putp(::fake::champ, 0x548, ::fake::season_list.data());
    ::fake::putp(::fake::champ, 0x550, ::fake::season_list.data() + ::fake::season_list.size());
    ::fake::put32(::fake::champ, 0x560, static_cast<uint32_t>(index));
}

void complete_calendar(Career &career, ::fake::Game &game, const std::vector<uint32_t> &order, bool sprint)
{
    for (int round = 1; round <= game.rounds; ++round) {
        ::fake::add_round(order);
        ::fake::publish_standings();
        publish_season_index(game.season_index);
        ::fake::put32(::fake::sessions.back(), 0x20, 15);
        game.round = round;
        ::fake::put32(::fake::season, 0x2a0, static_cast<uint32_t>(round - 1));
        publish_awards(game.season_index, round, order, sprint);
        {
            pc5_slot_fixture::CompletedWeekend completed(round);
            visit(career, game);
            career.game_save();
        }
        ::fake::putp(::fake::weekends, (round - 1) * sizeof(uintptr_t),
                     ::fake::calendar_weekends.at(round - 1).data());
    }
}

int score(const std::map<std::string, int> &board, const std::string &id)
{
    const auto value = board.find(id);
    return value == board.end() ? -1 : value->second;
}

} // namespace pc5_progression_fixture

void progressive_multi_year(::fake::Game &g, const json::Value &baseline)
{
    using namespace pc5_progression_fixture;
    using pc5_slot_fixture::open;
    begin("PC5: a saved historical career hands off once and keeps independent results and slots");
    const bool midseason = settings().midseason;
    const auto original_standings = g.ops_t.standings;
    g.toggle("midseason", false);
    g.ops_t.standings = nullptr;

    Career other(g, baseline, "f1_career_2026", "driver_career_sw_progressive:5cc5000000000004", "lewis_hamilton");
    other.group = kRealGroup;
    other.reported_year = 2017;
    const Pc1History other_history(other);
    Pc1History::publish(other_history.historical);
    open(other, g);
    other.game_save();
    other.unload();
    const SavePair other_saved = save_copies(g, other);
    check(saved_market(other_saved, other, 2017, 0, 0, 24, 0), "the independent 2017 slot has two matching opening copies");

    Career c(g, baseline, "f1_career_2026", "driver_career_sw_progressive:5cc5000000000005", "lewis_hamilton");
    c.group = kRealGroup;
    c.reported_year = 2025;
    const Pc1History history(c);
    auto final_grid = history.initial;
    final_grid.back().look = 10000 + static_cast<int>(final_grid.size()) - 1;
    Pc1History::publish(history.historical);
    g.rounds = 2;
    ::fake::set_calendar({0, 19});
    open(c, g);
    c.game_save();
    const auto opening_save = save_copies(g, c);
    const int opening_data_writes = g.data_sets, opening_file_writes = progressive_storage_writes(g, c);
    c.reported_year = 2016;
    visit(c, g);
    c.game_save();
    check(!market_active() && g_ov.waiting_lineup && save_copies(g, c) == opening_save &&
              g.data_sets == opening_data_writes && progressive_storage_writes(g, c) == opening_file_writes && g.seat_log.empty(),
          "a newly reported year below the catalogue revokes the active market's write authority");
    c.reported_year = 2025;
    visit(c, g);
    check(market_active() && g_state.year == 2025 && g_state.round == 0,
          "the verified owner year reopens the same historical market without a reload");
    const std::string team = g_state.player_team;
    const auto penultimate_order = player_and_teammate_first(history.historical);
    g.ops_t.standings = provide_standings;
    complete_calendar(c, g, penultimate_order, true);
    const auto *driver = g_state.driver(c.human);
    const auto *constructor = g_state.team(team);
    check(market_active() && g_state.real && g_state.round == 2 && g_state.finalised && g_state.verified_handoff_year == 0 &&
              driver && driver->starts == 2 && driver->wins == 2 && driver->points == 50 && g.seat_log.empty(),
          "the closing historical season records two GP wins and 50 GP driver points");
    check(constructor && constructor->points == 86 && score(g_state.championship.points, c.human) == 58 &&
              score(g_state.championship.constructors, team) == 101,
          "the closing constructor and sprint totals are 86, 58 and 101 (" +
              std::to_string(constructor ? constructor->points : -1) + ", " +
              std::to_string(score(g_state.championship.points, c.human)) + ", " +
              std::to_string(score(g_state.championship.constructors, team)) + ")");
    c.unload();
    const SavePair historical_saved = save_copies(g, c);
    check(saved_market(historical_saved, c, 2025, 0, 2, 2, 0),
          "both closing historical copies persist the completed calendar before the handoff");

    g.ops_t.standings = nullptr;
    c.next_season();
    g.rounds = 3;
    ::fake::set_calendar({0, 12, 23});
    publish_season_index(1);
    ::fake::put32(::fake::season, 0x2a0, 0);
    Pc1History::publish(final_grid);
    c.reported_year = 2026;
    g.season_index = 2;
    open(c, g);
    const int data_writes = g.data_sets, file_writes = progressive_storage_writes(g, c);
    auto held = [&](const char *message) {
        c.game_save();
        check(!market_active() && g_ov.waiting_lineup && g_state.year == 2025 &&
                  g_state.verified_handoff_year == 0 && g_state.round == 2 &&
                  save_copies(g, c) == historical_saved && save_copies(g, other) == other_saved &&
                  g.data_sets == data_writes && progressive_storage_writes(g, c) == file_writes && g.seat_log.empty(),
              message);
    };
    held("a skipped season index cannot consume the saved historical result or claim the final grid");
    g.season_index = 1;
    c.reported_year = 2027;
    visit(c, g);
    held("an unsupported owner year cannot skip the verified final-year handoff");
    c.reported_year = 2026;
    Pc1History::publish(history.historical);
    visit(c, g);
    held("the right year with the previous season's grid still leaves both slots untouched");

    Pc1History::publish(final_grid);
    visit(c, g);
    c.game_save();
    const auto *closed = g_state.driver(c.human);
    check(market_active() && g_state.year == 2026 && !g_state.real && g_state.round == 0 &&
              g_state.championship.points.empty() && g_state.championship.constructors.empty() &&
              closed && closed->starts == 0 && closed->c_starts == 2 && closed->c_points == 50 &&
              saved_market(save_copies(g, c), c, 2026, 1, 0, 3, 2026) && g.seat_log.empty(),
          "the verified final grid hands off with a durable marker, cleared standings and the prior career totals");

    // The same callback can arrive again or be entirely absent on a later reload.
    const int handoff_news = g_state.next_news_id, handoff_report = g_report_seq;
    const auto handoff_moves = g_state.history.size();
    career::events::SeasonStart final_notice{sizeof(final_notice), 1, 2026, 1};
    g.hook("career.season.start", &final_notice);
    visit(c, g);
    check(g_report_seq == handoff_report, "a duplicate final-year callback does not replay a race report");
    c.game_save();
    c.unload();
    open(c, g);
    check(market_active() && g_state.year == 2026 && !g_state.real && g_state.next_news_id == handoff_news &&
              g_state.history.size() == handoff_moves && g_state.verified_handoff_year == 2026 &&
              g_report_seq == 0 && g.seat_log.empty(),
          "a duplicate season callback and reopening the final grid do not replay handoff news, reports or moves");

    g.ops_t.standings = provide_standings;
    complete_calendar(c, g, player_and_teammate_first(final_grid), false);
    const auto *final_driver = g_state.driver(c.human);
    check(market_active() && g_state.round == 3 && g_state.results_read == 3 && final_driver &&
              final_driver->points == 75 && final_driver->starts == 3 &&
              ss::career_totals(g_state, *final_driver).points == 125 &&
              score(g_state.championship.constructors, g_state.player_team) == 129,
          "final-year driver and constructor standings contain only its three GPs and the career retains both years");

    g.ops_t.standings = nullptr;
    c.next_season();
    g.rounds = 16;
    ::fake::set_calendar(std::vector<uint8_t>(16, 0));
    publish_season_index(2);
    ::fake::put32(::fake::season, 0x2a0, 0);
    visit(c, g); // The owner can still report the last catalogue year.
    c.game_save();
    check(market_active() && g_state.year == 2027 && !g_state.real && g_ov.year == 2027 && g_ov.rounds == 16 &&
              g_ov.f2_prospects && saved_market(save_copies(g, c), c, 2027, 2, 0, 16, 2026),
          "ordinary Team HQ and both saved copies use the new 16-round calendar before its first race");

    const auto ordinary_opening = save_copies(g, c);
    const int ordinary_data_writes = g.data_sets, ordinary_file_writes = progressive_storage_writes(g, c);
    const int opening_news_id = g_state.next_news_id, opening_report = g_report_seq;
    const auto opening_seat_requests = g.seat_log.size();
    g.round = 2;
    ::fake::put32(::fake::season, 0x2a0, 1);
    g.ops_t.standings = provide_standings; // The last published table still describes the three 2026 GPs.
    visit(c, g);
    c.game_save();
    check(!market_active() && g_state.round == 0 && player_starts() == 0 && g_state.result_keys.empty() &&
              g_state.next_news_id == opening_news_id && g_report_seq == opening_report &&
              g.seat_log.size() == opening_seat_requests &&
              save_copies(g, c) == ordinary_opening && g.data_sets == ordinary_data_writes &&
              progressive_storage_writes(g, c) == ordinary_file_writes,
          "stale final-year standings hold the ordinary GP without results, news, seat requests or save writes");

    auto first_order = player_and_teammate_first(final_grid);
    std::swap(first_order[0], first_order[1]);
    ::fake::add_round(first_order);
    ::fake::publish_standings();
    publish_season_index(2);
    ::fake::put32(::fake::sessions.back(), 0x20, 15);
    publish_awards(2, 1, first_order, false);
    visit(c, g);
    const auto first_result_keys = g_state.result_keys;
    const int first_report = g_report_seq;
    visit(c, g);
    const auto *first_driver = g_state.driver(c.human);
    check(market_active() && g_state.round == 1 && g_state.results_read == 1 && first_driver &&
              first_driver->starts == 1 && first_driver->wins == 0 && first_driver->points == 18 &&
              score(g_state.championship.points, c.human) == 18 && first_result_keys.size() == 1 &&
              first_result_keys == g_state.result_keys && first_report == opening_report + 1 && g_report_seq == first_report,
          "corrected ordinary standings count the new GP and award the player 18 points once without reloading");

    g.ops_t.standings = nullptr;
    for (int race = 2; race <= 8; ++race) {
        c.finish_race();
        publish_season_index(2);
        ::fake::put32(::fake::sessions.back(), 0x20, 15);
        ::fake::put32(::fake::season, 0x2a0, static_cast<uint32_t>(race));
        visit(c, g);
        if (race == 7)
            check(g_ov.round == 7 && g_ov.f2_prospects && g_state.f2_table.empty(), "ordinary F2 shows prospects through round seven");
    }
    const auto *ordinary_driver = g_state.driver(c.human);
    check(market_active() && g_state.year == 2027 && g_ov.round == 8 && !g_ov.f2_prospects &&
              !g_ov.f2.empty() && !g_state.f2_table.empty() && g_ov.f2.front().id == g_state.f2_table.front() &&
              ordinary_driver && ordinary_driver->c_starts == 5 && ordinary_driver->c_points == 125 &&
              ss::career_totals(g_state, *ordinary_driver).starts == 13,
          "round eight shows simulated F2 standings and 13 once-counted GPs across all three seasons");
    const int ordinary_news = g_state.next_news_id, report = g_report_seq;
    const auto ordinary_moves = g_state.history.size(), seat_requests = g.seat_log.size();
    const auto result_keys = g_state.result_keys;
    visit(c, g);
    check(g_report_seq == report, "repeated ordinary Team HQ does not issue another race report");
    c.game_save();
    c.unload();
    open(c, g);
    check(market_active() && g_state.year == 2027 && g_state.verified_handoff_year == 2026 &&
              g_state.next_news_id == ordinary_news && g_state.history.size() == ordinary_moves &&
              g.seat_log.size() == seat_requests && g_state.result_keys == result_keys && player_starts() == 8 &&
              g_report_seq == 0 && save_copies(g, other) == other_saved,
          "ordinary reload keeps the handoff, results, news and moves once and leaves the other slot byte-identical");
    c.unload();

    other.group = "f1_career_2026";
    other.build_rows();
    other.group = kRealGroup;
    Pc1History::publish(other_history.historical);
    open(other, g);
    check(market_active() && g_state.career == other.id && g_state.year == 2017 && g_state.real &&
              g_state.verified_handoff_year == 0 && player_starts() == 0,
          "switching back opens the unrelated historical slot without carrying over the handoff or races");
    other.unload();
    ::fake::set_calendar({});
    g.ops_t.standings = original_standings;
    g.toggle("midseason", midseason);
    end();
}
