#pragma once

// This fixture constructs provider rows from the installed catalogue rather than
// using the addon's grid builder as its own test oracle.
namespace catalogue_matrix {

using Seat = std::pair<int, int>;

struct Entry {
    std::string driver;
    uint32_t look = 0;

    bool operator==(const Entry &) const = default;
};

using Grid = std::map<Seat, Entry>;

class Fixture {
public:
    explicit Fixture(::fake::Game &game, const json::Value &data) : g(game)
    {
        std::set<uint32_t> used;
        const auto &people = *data["pool"].if_array();
        for (const auto &p : people)
            if (p["stat_id"].is_int())
                used.insert(static_cast<uint32_t>(p["stat_id"].as_int()));
        uint32_t next = 1000;
        for (const auto &p : people) {
            const std::string id(p["driver"].as_string());
            while (used.count(next))
                ++next;
            const auto stat = p["stat_id"].is_int() ? static_cast<uint32_t>(p["stat_id"].as_int()) : next++;
            people_by_id.emplace(id, Person{stat, std::string(p["ref"].as_string()),
                                           p["default_look"]["stat_id"].as_int(-1)});
        }
        std::set<uint32_t> team_stats;
        for (const auto &slot : *data["slots"].if_array())
            if (slot["team_stat_id"].as_int() >= 0)
                team_stats.insert(static_cast<uint32_t>(slot["team_stat_id"].as_int()));
        uint32_t next_team = 900;
        for (const auto &slot : *data["slots"].if_array()) {
            const auto declared = slot["team_stat_id"].as_int();
            while (team_stats.count(next_team))
                ++next_team;
            // Reproduce the core's label lookup for provider-owned teams that have no fixed stat.
            const uint32_t stat = declared == -1 ? next_team++ : static_cast<uint32_t>(declared);
            teams.emplace(static_cast<int>(slot["slot"].as_int()), Team{std::string(slot["team"].as_string()), stat});
        }
    }

    void publish(const Grid &grid, Seat player, bool created)
    {
        ::fake::rows.clear();
        for (const auto &[id, p] : people_by_id) {
            g.driver_stats[id] = p.stat;
            if (!p.ref.empty())
                g.driver_stats[p.ref] = p.stat;
        }
        for (const auto &[slot, team] : teams)
            g.team_stats[team.label] = team.stat;

        const uint32_t custom_stat = people_by_id.at(grid.rbegin()->second.driver).stat;
        std::set<std::string> on_grid;
        for (const auto &[seat, entry] : grid) {
            const auto &person = people_by_id.at(entry.driver);
            const auto team = teams.at(seat.first).stat;
            const bool human = seat == player;
            const bool custom = human && created;
            const uint32_t stat = custom ? custom_stat : person.stat;
            const size_t offset = ::fake::rows.size();
            ::fake::add_row(stat, team, seat.second, human, custom ? -1 : int64_t(entry.look));
            if (human) {
                const uint32_t key = (stat << 16) | (custom ? 1u : 0u);
                ::fake::put32(::fake::rows, offset + rows::kDriver, key);
                ::fake::career_state.player_driver = key;
                ::fake::career_state.player_team = team << 16;
                ::fake::career_state.has_player = 1;
            }
            if (!custom)
                on_grid.insert(entry.driver);
        }
        for (const auto &[id, p] : people_by_id)
            if (!on_grid.count(id))
                ::fake::add_row(p.stat, -1, -1, false, p.look);
        ::fake::publish();
    }

    std::string team_at(Seat seat) const { return teams.at(seat.first).label; }

private:
    struct Person {
        uint32_t stat;
        std::string ref;
        int64_t look;
    };
    struct Team {
        std::string label;
        uint32_t stat;
    };

    ::fake::Game &g;
    std::map<std::string, Person> people_by_id;
    std::map<int, Team> teams;
};

struct Season {
    Grid opening;
    std::vector<uint8_t> calendar;
    std::vector<Grid> weekends;
    std::set<Seat> changed_seats;
    std::vector<std::set<Seat>> reserved_seats;
    std::vector<std::set<std::string>> reserved_drivers;
    int moves = 0;
    int mapped_moves = 0;
};

Season expected_season(const json::Value &season)
{
    Season result;
    for (const auto &t : *season["teams"].if_array())
        for (const auto &d : *t["drivers"].if_array())
            result.opening.emplace(Seat{static_cast<int>(t["slot"].as_int()), static_cast<int>(d["position"].as_int())},
                                   Entry{std::string(d["driver"].as_string()),
                                         static_cast<uint32_t>(d["look"]["stat_id"].as_int())});

    const auto *calendar = season["calendar"].if_array();
    const int count = calendar ? static_cast<int>(calendar->size()) : 24;
    for (int i = 0; i < count; ++i) {
        // Use distinct synthetic IDs for unsupported historical circuits. The final
        // year does not have a historical calendar in this catalogue.
        const int track = calendar ? static_cast<int>((*calendar)[i]["track"].as_int(-1)) : -1;
        result.calendar.push_back(static_cast<uint8_t>(track < 0 ? 100 + i : track));
    }
    result.reserved_seats.resize(count);
    result.reserved_drivers.resize(count);
    auto mapped = [&](int nominal) {
        if (nominal <= 1 || nominal > count)
            return nominal;
        // With equal-length calendars, the provider uses the first occurrence of
        // a nearby circuit, including repeated Bahrain/Silverstone layouts.
        const uint8_t circuit = result.calendar[nominal - 1];
        const int first = 1 + static_cast<int>(std::find(result.calendar.begin(), result.calendar.end(), circuit) -
                                              result.calendar.begin());
        return nominal - first <= (count + 3) / 4 ? first : nominal;
    };

    struct Change {
        Seat seat;
        Entry incoming;
        int return_at;
    };
    std::map<int, std::vector<Change>> starts;
    int last_start = 1;
    if (const auto *changes = season["changes"].if_array())
        for (const auto &row : *changes) {
            const Seat seat{static_cast<int>(row["slot"].as_int()), static_cast<int>(row["seat"].as_int())};
            const int nominal = static_cast<int>(row["round"].as_int());
            const int start = std::max(last_start, mapped(nominal));
            const int until = static_cast<int>(row["until_round"].as_int());
            int return_at = 0;
            if (until) {
                const int duration = until - nominal;
                return_at = mapped(until);
                if (return_at <= start)
                    return_at = start + duration;
                if (row["kind"].as_string() == "stand_in")
                    return_at = std::min(return_at, start + duration);
                if (start < count)
                    return_at = std::min(return_at, count);
                return_at = std::max(return_at, start + 1);
            }
            result.mapped_moves += start != nominal || return_at != until;
            for (int round = 1; round <= std::min(count, std::max(start, return_at)); ++round) {
                result.reserved_seats[round - 1].insert(seat);
                result.reserved_drivers[round - 1].emplace(row["in"].as_string());
                result.reserved_drivers[round - 1].emplace(row["out"].as_string());
            }
            ++result.moves;
            result.changed_seats.insert(seat);
            starts[start].push_back({seat, {std::string(row["in"].as_string()),
                                          static_cast<uint32_t>(row["look"]["stat_id"].as_int())}, return_at});
            last_start = start;
        }
    Grid current = result.opening;
    std::map<int, Grid> returning;
    for (int round = 1; round <= count; ++round) {
        if (auto entry = returning.find(round); entry != returning.end())
            for (const auto &[seat, driver] : entry->second)
                current.at(seat) = driver;
        if (auto entry = starts.find(round); entry != starts.end())
            for (const auto &change : entry->second) {
                auto &driver = current.at(change.seat);
                if (change.return_at)
                    returning[change.return_at].emplace(change.seat, driver);
                driver = change.incoming;
            }
        result.weekends.push_back(current);
    }
    return result;
}

bool opening_seats_match(const Fixture &fixture, const Grid &expected, Seat human, bool custom)
{
    return std::all_of(expected.begin(), expected.end(), [&](const auto &item) {
        const auto &[seat, entry] = item;
        const auto *team = g_state.team(fixture.team_at(seat));
        return team && team->seats[seat.second] == (seat == human && custom ? "player" : entry.driver);
    });
}

} // namespace catalogue_matrix

void progressive_catalogue_matrix(::fake::Game &g, const json::Value &baseline)
{
    using namespace catalogue_matrix;
    begin("PC2 installed Progressive catalogue matrix");
    if (!load_real_data() || !progressive_catalogue_valid()) {
        check(false, "the installed Progressive catalogue is available and internally consistent");
        end();
        return;
    }
    const json::Value &data = g_real;
    Fixture fixture(g, data);
    const int final_year = static_cast<int>(data["years"].if_array()->back().as_int());
    int total_years = 0, total_rounds = 0, total_moves = 0, mapped_moves = 0;
    for (const auto &declared : *data["years"].if_array()) {
        const int year = static_cast<int>(declared.as_int());
        const std::string name = std::to_string(year);
        const Season expected = expected_season(data["seasons"][name]);
        const auto player = std::find_if(expected.opening.begin(), expected.opening.end(), [&](const auto &entry) {
            return !expected.changed_seats.count(entry.first) && entry.first != expected.opening.rbegin()->first;
        });
        if (player == expected.opening.end()) {
            check(false, name + " provides a player seat outside its scheduled substitutions");
            continue;
        }
        const Seat human = player->first;
        const bool final = year == final_year;
        Career c(g, baseline, "f1_career_2026",
                 final ? "driver_career_sw_progressive:{catalogue-final}" : "f1_career_sw_progressive.driver_career:new177",
                 player->second.driver);
        c.group = kRealGroup;
        c.reported_year = year;
        g.rounds = static_cast<int>(expected.calendar.size());
        ::fake::set_calendar(expected.calendar);
        fixture.publish(expected.weekends.front(), human, true);
        c.load();
        visit(c, g);
        check(market_active() && g_state.year == year && g_state.round == 0 && g_state.real != final &&
                  g_state.player == "player" && opening_seats_match(fixture, expected.weekends.front(), human, true),
              name + " opens on the known full roster with a custom player" +
              (final ? " and hands off to the ordinary market" : " while the launcher ID is provisional"));
        if (final)
            check(g_state.verified_handoff_year == year, name + " records a verified final-year handoff");
        else
            check(!g.files.count(storage_path(c.id)) && !g.career_data.count(c.id + "|" + kAddon),
                  name + " leaves both temporary save destinations unused");

        std::string failing, negative_failures, named_failures, reservation_failures, dynamic_failures;
        for (int round = 1; round <= g.rounds; ++round) {
            const auto &grid = expected.weekends[round - 1];
            ::fake::put32(::fake::season, 0x2a0, static_cast<uint32_t>(round - 1));
            g.round = round;
            std::vector<RealSeat> live;
            std::string why;
            fixture.publish(grid, human, false);
            if (!read_real_grid(live, why) || !progressive_lineup_matches(year, round, g.rounds, live))
                named_failures += " " + std::to_string(round);
            fixture.publish(grid, human, true);
            if (!read_real_grid(live, why) || !progressive_lineup_matches(year, round, g.rounds, live) || live.empty()) {
                failing += " " + std::to_string(round);
                continue;
            }
            auto wrong = live;
            const auto ai = std::find_if(wrong.begin(), wrong.end(), [](const RealSeat &seat) { return !seat.human; });
            const auto other = std::find_if(wrong.begin(), wrong.end(), [&](const RealSeat &seat) {
                return !seat.human && seat.team != ai->team;
            });
            std::swap(ai->team, other->team);
            std::swap(ai->seat, other->seat);
            if (!progressive_live_lineup_valid(year, wrong))
                dynamic_failures += " " + std::to_string(round);
            auto wrong_look = live;
            std::set<std::pair<std::string, int>> reserved, expected_reserved;
            std::set<std::string> drivers;
            for (const auto &seat : expected.reserved_seats[round - 1])
                expected_reserved.emplace(fixture.team_at(seat), seat.second);
            if (!historical_transfer_exclusions(year, round, round, g.rounds, reserved, drivers) ||
                reserved != expected_reserved || drivers != expected.reserved_drivers[round - 1])
                reservation_failures += " " + std::to_string(round);
            ++wrong_look[std::distance(wrong.begin(), ai)].look;
            const bool wrong_ai = progressive_lineup_matches(year, round, g.rounds, wrong_look);
            const uint32_t key = ::fake::career_state.player_driver;
            ::fake::career_state.player_driver ^= 1;
            const bool wrong_player = progressive_lineup_matches(year, round, g.rounds, live);
            ::fake::career_state.player_driver = key;
            if (wrong_ai || wrong_player)
                negative_failures += " " + std::to_string(round);
        }
        check(reservation_failures.empty(), name + " protects the scheduled seats and drivers. Failing rounds:" +
                                               reservation_failures);
        check(dynamic_failures.empty(), name + " recognizes the drivers after an unrelated two-team swap. Failing rounds:" +
                                           dynamic_failures);
        check(named_failures.empty(), name + " matches the named lineup in all " + std::to_string(g.rounds) +
                                          " calendar rounds. Failing rounds:" + named_failures);
        check(failing.empty(), name + " matches the custom lineup in all " + std::to_string(g.rounds) +
                                  " calendar rounds. Failing rounds:" + failing);
        check(negative_failures.empty(), name + " rejects changed AI looks and mismatched player keys. Failing rounds:" +
                                            negative_failures);
        if (year == 2017) {
            const Seat replaced{9, 1}; // Giovinazzi occupies this catalogue seat at the opener.
            check(expected.changed_seats.count(replaced) != 0, "2017 contains a scheduled change at Sauber");
            g.round = 1;
            ::fake::put32(::fake::season, 0x2a0, 0);
            fixture.publish(expected.weekends.front(), replaced, true);
            std::vector<RealSeat> live;
            std::string why;
            check(read_real_grid(live, why) && progressive_lineup_matches(year, 1, g.rounds, live),
                  "an exact custom player can occupy the seat assigned to the opening stand-in");
            ::fake::career_state.player_team ^= (1u << 16);
            check(!progressive_lineup_matches(year, 1, g.rounds, live),
                  "the scheduled change does not excuse a wrong player team");
        }

        check(g.seat_log.empty(), name + " left game seat assignments to Progressive");
        c.unload();
        ++total_years;
        total_rounds += g.rounds;
        total_moves += expected.moves;
        mapped_moves += expected.mapped_moves;
    }
    // Keep one slot loaded across the historical-to-ordinary boundary.
    const Season prior = expected_season(data["seasons"][std::to_string(final_year - 1)]);
    const Season final = expected_season(data["seasons"][std::to_string(final_year)]);
    const Seat driver_seat = prior.opening.begin()->first;
    Career turning(g, baseline, "f1_career_2026", "driver_career_sw_progressive:{catalogue-transition}",
                   prior.opening.at(driver_seat).driver);
    turning.group = kRealGroup;
    turning.reported_year = final_year - 1;
    g.rounds = static_cast<int>(prior.calendar.size());
    ::fake::set_calendar(prior.calendar);
    fixture.publish(prior.weekends.front(), driver_seat, true);
    turning.load();
    visit(turning, g);
    check(market_active() && g_state.year == final_year - 1 && g_state.real,
          "a stable custom career opens in the last historical season");
    turning.next_season();
    turning.reported_year = final_year;
    g.rounds = static_cast<int>(final.calendar.size());
    ::fake::set_calendar(final.calendar);
    fixture.publish(final.weekends.front(), driver_seat, true);
    visit(turning, g);
    check(market_active() && g_state.year == final_year && !g_state.real && g_state.season_index == 1 &&
              g_state.verified_handoff_year == final_year && g_state.player == "player",
          "the same custom career crosses into the confirmed ordinary market");
    turning.unload();

    std::printf("  checked %d declared years, %d calendar rounds per player type, %d scheduled changes (%d remapped)\n",
                total_years, total_rounds, total_moves, mapped_moves);
    end();
}
