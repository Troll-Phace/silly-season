// 1.1.0 phase 2: history mode for Progressive Career on the Swofty Seasons (swofty.swofty-seasons-progressive).
// Its careers keep their own data group; every season the addon puts the real line-up on the grid. Silly Season
// reads the addon's data/years.json (the addon copies data/ to the game folder for its plugin), tells the real
// moves to next season's grid through the season, and never writes a seat while the real years last. The years
// are the data's own (2010 to 2026 since Progressive 0.8.0): from the last one on, Progressive leaves
// the grid free and Silly Season's own market takes over.
// Included by plugin.cpp inside its anonymous namespace, after the real-grid reader.

json::Value g_real;                                      // Progressive's data/years.json
bool g_real_ok = false;
std::map<int, std::set<uint32_t>> g_real_looks;          // year -> the stat ids of that year's looks on the grid
std::map<int, std::string> g_real_slots;                 // career slot -> the market's team
int g_real_first = 0, g_real_last = 0;                   // the real years the data covers

// drivers of the real seasons the baseline doesn't have (the season addons' own and the ones who left before 2025)
const std::map<std::string, ss::RealPerson> &real_people()
{
    static const std::map<std::string, ss::RealPerson> people = {
        {"daniel_ricciardo", {"Daniel Ricciardo", "australia", 1989}}, {"sw20_kvyat", {"Daniil Kvyat", "russia", 1994}},
        {"kevin_magnussen", {"Kevin Magnussen", "denmark", 1992}},    {"sw21_raikkonen", {"Kimi Räikkönen", "finland", 1979}},
        {"sw20_grosjean", {"Romain Grosjean", "france", 1986}},       {"sw22_vettel", {"Sebastian Vettel", "germany", 1987}},
        {"sw21_giovinazzi", {"Antonio Giovinazzi", "italy", 1993}},   {"sw19_kubica", {"Robert Kubica", "poland", 1984}},
        {"jack_aitken", {"Jack Aitken", "britain", 1995}},            {"sw22_latifi", {"Nicholas Latifi", "canada", 1995}},
        {"sw22_schumacher", {"Mick Schumacher", "germany", 1999}},    {"sw21_mazepin", {"Nikita Mazepin", "russia", 1999}},
        {"guanyu_zhou", {"Guanyu Zhou", "china", 1999}},              {"sw23_devries", {"Nyck de Vries", "netherlands", 1995}},
        {"logan_sargeant", {"Logan Sargeant", "usa", 2000}},          {"jack_doohan", {"Jack Doohan", "australia", 2003}},
        {"valtteri_bottas", {"Valtteri Bottas", "finland", 1989}},    {"sergio_perez", {"Sergio Pérez", "mexico", 1990}},
        {"arvid_lindblad", {"Arvid Lindblad", "britain", 2007}},        {"yuki_tsunoda", {"Yuki Tsunoda", "japan", 2000}},
        // 2016 to 2018 (the Swofty Seasons 2016, 2017 and 2018)
        {"sw16_rosberg", {"Nico Rosberg", "germany", 1985}},          {"sw16_gutierrez", {"Esteban Gutiérrez", "mexico", 1991}},
        {"sw16_haryanto", {"Rio Haryanto", "indonesia", 1993}},       {"sw16_nasr", {"Felipe Nasr", "brazil", 1992}},
        {"sw17_massa", {"Felipe Massa", "brazil", 1981}},             {"sw17_palmer", {"Jolyon Palmer", "britain", 1991}},
        {"sw17_wehrlein", {"Pascal Wehrlein", "germany", 1994}},      {"sw18_ericsson", {"Marcus Ericsson", "sweden", 1990}},
        {"sw18_hartley", {"Brendon Hartley", "new_zealand", 1989}},   {"sw18_sirotkin", {"Sergey Sirotkin", "russia", 1995}},
        {"sw18_vandoorne", {"Stoffel Vandoorne", "belgium", 1992}},
        // 2015 (the Swofty Seasons 2015)
        {"sw15_maldonado", {"Pastor Maldonado", "venezuela", 1985}},  {"sw15_merhi", {"Roberto Merhi", "spain", 1991}},
        {"sw15_stevens", {"Will Stevens", "britain", 1991}},
        // 2014 (Progressive 0.5.0 and the Swofty Seasons 2014, 15 Nov)
        {"sw14_bianchi", {"Jules Bianchi", "france", 1989}},           {"sw14_chilton", {"Max Chilton", "britain", 1991}},
        {"sw14_kobayashi", {"Kamui Kobayashi", "japan", 1986}},        {"sw14_sutil", {"Adrian Sutil", "germany", 1983}},
        {"sw14_vergne", {"Jean-Éric Vergne", "france", 1990}},
        // 2012 and 2013 (Progressive's data starts in 2012 since 20 Nov)
        {"sw13_pic", {"Charles Pic", "france", 1990}},                 {"sw13_webber", {"Mark Webber", "australia", 1976}},
        {"sw13_di_resta", {"Paul di Resta", "scotland", 1986}},       {"sw13_van_der_garde", {"Giedo van der Garde", "netherlands", 1985}},
        {"sw12_bruno_senna", {"Bruno Senna", "brazil", 1983}},         {"sw12_heikki_kovalainen", {"Heikki Kovalainen", "finland", 1981}},
        {"sw12_vitaly_petrov", {"Vitaly Petrov", "russia", 1984}},     {"sw12_timo_glock", {"Timo Glock", "germany", 1982}},
        {"sw12_pedro_de_la_rosa", {"Pedro de la Rosa", "spain", 1971}}, {"michael_schumacher", {"Michael Schumacher", "germany", 1969}},
        // 2010 and 2011 (Progressive 0.8.0 and the Swofty Seasons 2010 and 2011, 24 Nov)
        {"sw11_rubens_barrichello", {"Rubens Barrichello", "brazil", 1972}}, {"sw11_nick_heidfeld", {"Nick Heidfeld", "germany", 1977}},
        {"sw11_jarno_trulli", {"Jarno Trulli", "italy", 1974}},       {"sw11_vitantonio_liuzzi", {"Vitantonio Liuzzi", "italy", 1981}},
        {"sw11_sebastien_buemi", {"Sébastien Buemi", "switzerland", 1988}}, {"sw11_jaime_alguersuari", {"Jaime Alguersuari", "spain", 1990}},
        {"sw11_jerome_dambrosio", {"Jérôme d'Ambrosio", "belgium", 1985}}, {"sw10_lucas_di_grassi", {"Lucas di Grassi", "brazil", 1984}},
    };
    return people;
}

bool load_real_data()
{
    if (g_real_ok)
        return true;
    std::vector<std::string> paths = {dll_dir() + "\\..\\..\\swofty.swofty-seasons-progressive\\data\\years.json"};
    if (const char *la = std::getenv("LOCALAPPDATA"))
        paths.push_back(std::string(la) + "\\Swofty\\addons\\swofty.swofty-seasons-progressive\\data\\years.json");
    for (const std::string &path : paths) {
        std::ifstream f(path, std::ios::binary);
        if (!f)
            continue;
        std::stringstream text;
        text << f.rdbuf();
        json::Error err;
        json::Value v = json::parse(text.str(), &err);
        if (!v["seasons"].is_object() || !v["slots"].is_array())
            continue;
        g_real = std::move(v);
        g_real_ok = true;
        log("[silly-season] history: Progressive's line-ups read from %s", path.c_str());
        break;
    }
    if (!g_real_ok) {
        log("[silly-season] history: Progressive's data/years.json was not found; Silly Season stays out of this career");
        return false;
    }
    for (const json::Value &s : *g_real["slots"].if_array())
        g_real_slots[static_cast<int>(s["slot"].as_int())] = std::string(s["team"].as_string());
    // 1.1.3: the drivers' own stat ids and their looks' are two tables. A career row holds both (+0x50 and +0x54);
    // 1.1.0-1.1.2 kept them in one and matched the rows' drivers against the looks, so no year was ever recognised
    auto look = [](const json::Value &v, const std::string &id) {
        if (v.is_int() && !id.empty())
            g_real_look_ids[static_cast<uint32_t>(v.as_int())] = id;
    };
    if (const json::Array *pool = g_real["pool"].if_array())
        for (const json::Value &p : *pool) {
            std::string id(p["driver"].as_string());
            if (p["stat_id"].is_int() && !id.empty())
                g_real_stats.emplace(static_cast<uint32_t>(p["stat_id"].as_int()), id);
            look(p["default_look"]["stat_id"], id);
            if (const json::Object *looks = p["looks"].if_object())
                for (const auto &[year, l] : *looks)
                    look(l["stat_id"], id);
        }
    for (const auto &[ytext, season] : *g_real["seasons"].if_object()) {
        int year = 0;
        const auto result = std::from_chars(ytext.data(), ytext.data() + ytext.size(), year);
        if (result.ec != std::errc{} || result.ptr != ytext.data() + ytext.size() || std::to_string(year) != ytext)
            continue;
        g_real_first = g_real_first ? std::min(g_real_first, year) : year;
        g_real_last = std::max(g_real_last, year);
        if (const json::Array *teams = season["teams"].if_array())
            for (const json::Value &t : *teams)
                if (const json::Array *drivers = t["drivers"].if_array())
                    for (const json::Value &d : *drivers)
                        if (d["look"]["stat_id"].is_int()) {
                            uint32_t s = static_cast<uint32_t>(d["look"]["stat_id"].as_int());
                            look(d["look"]["stat_id"], std::string(d["driver"].as_string()));
                            g_real_looks[year].insert(s);
                        }
        if (const json::Array *changes = season["changes"].if_array()) // a stand-in's look for his rounds
            for (const json::Value &c : *changes)
                look(c["look"]["stat_id"], std::string(c["in"].as_string()));
    }
    log("[silly-season] history: %d to %d, %zu driver look(s) and %zu driver stat id(s) known", g_real_first, g_real_last,
        g_real_look_ids.size(), g_real_stats.size());
    return true;
}

namespace progressive_lineup {

using Seat = std::pair<int, int>; // one-based catalogue slot, zero-based seat

struct Driver {
    std::string_view id;
    uint32_t look;

    bool operator==(const Driver &) const = default;
};

using Grid = std::map<Seat, Driver>;
using Pool = std::map<std::string_view, const json::Value *>;

struct Change {
    Seat seat;
    std::string_view out;
    Driver in;
    int at;
    int until; // zero for a permanent change
    bool stand_in;
};

bool integer(const json::Value &value, int low, int high)
{
    return value.is_int() && value.as_int() >= low && value.as_int() <= high;
}

bool valid_stat(int64_t stat)
{
    return stat >= 0 && stat <= UINT16_MAX && stat != (rows::kNoKey >> 16);
}

std::optional<Driver> driver(const json::Value &row, const char *field, const Pool &pool)
{
    const auto id = row[field].as_string();
    const json::Value &look = row["look"]["stat_id"];
    if (!pool.count(id) || !look.is_int() || !valid_stat(look.as_int()))
        return {};
    return Driver{id, static_cast<uint32_t>(look.as_int())};
}

bool unique_drivers(const Grid &grid)
{
    std::set<std::string_view> drivers;
    std::set<uint32_t> looks;
    for (const auto &[seat, driver] : grid)
        if (!drivers.insert(driver.id).second || !looks.insert(driver.look).second)
            return false;
    return true;
}

std::vector<uint8_t> live_tracks(int round, int rounds)
{
    // Existing guarded championship reader, using the SDK's experimental
    // Season weekend list and Weekend::track_stat_id (game/career.hpp).
    const uintptr_t season = game_data::current_season();
    if (!season)
        return {};
    const uintptr_t begin = game_data::ptr(season + 0x288), end = game_data::ptr(season + 0x290);
    if (game_data::count(begin, end, sizeof(uintptr_t), 64) != static_cast<size_t>(rounds))
        return {};
    uint32_t current = 0;
    if (!rows::copy(&current, season + 0x2a0, sizeof current) || current >= static_cast<uint32_t>(rounds))
        return {};

    std::set<uintptr_t> weekends;
    std::vector<uint8_t> tracks;
    for (int at = 0; at < rounds; ++at) {
        const uintptr_t weekend = game_data::ptr(begin + at * sizeof(uintptr_t));
        uint8_t live = 0;
        if (!weekend || !weekends.insert(weekend).second || !rows::copy(&live, weekend + 0x278, sizeof live) || live == UINT8_MAX)
            return {};
        if (static_cast<uint32_t>(at) == current) {
            uint32_t progress = 0;
            if (!rows::copy(&progress, weekend + 0x23c, sizeof progress) || at + 1 + (progress != 0) != round)
                return {};
        }
        tracks.push_back(live);
    }
    return tracks;
}

uint8_t canonical_track(uint8_t actual)
{
    // The provider maps these alternate track layouts before matching a race.
    static const std::map<uint8_t, uint8_t> aliases{
        {21, 3}, {22, 7}, {23, 15}, {24, 13}, {25, 17}, {34, 0}, {35, 3},
        {36, 13}, {37, 27}, {38, 30}, {39, 7}, {40, 17}, {41, 26},
    };
    const auto it = aliases.find(actual);
    return it == aliases.end() ? actual : it->second;
}

int scaled_round(int position, int live_rounds, int historical_rounds)
{
    return (2 * position * live_rounds + historical_rounds) / (2 * historical_rounds);
}

// Progressive 0.8.12 matches the first occurrence of a historical circuit
// close to the proportional round. Round 1 always applies at round 1.
int mapped_round(int historical, const json::Array &calendar, const std::vector<uint8_t> &tracks)
{
    const int historical_rounds = static_cast<int>(calendar.size());
    const int rounds = static_cast<int>(tracks.size());
    if (historical == 1)
        return 1;
    if (historical > historical_rounds)
        return rounds + 1;
    const int scaled = std::clamp(scaled_round(historical, rounds, historical_rounds), 1, rounds);
    const auto &track = calendar[historical - 1]["track"];
    if (track.is_int()) {
        const auto same = std::find_if(tracks.begin(), tracks.end(), [&](uint8_t actual) {
            return canonical_track(actual) == track.as_int();
        });
        if (same != tracks.end()) {
            const int ordinal = 1 + static_cast<int>(same - tracks.begin());
            const int distance = std::abs(ordinal * historical_rounds - rounds * historical);
            if (distance <= std::max(3, (rounds + 3) / 4) * historical_rounds)
                return ordinal;
        }
    }
    return scaled;
}

bool apply_changes(const std::map<int, std::vector<Change>> &starts, int round, Grid &grid)
{
    // Returns happen first. Apply swaps together before checking that each
    // driver occupies one seat.
    std::map<int, Grid> returns;
    std::set<Seat> temporary;
    for (int at = 1; at <= round; ++at) {
        const auto back = returns.find(at);
        const auto next = starts.find(at);
        if (back != returns.end())
            for (const auto &[seat, driver] : back->second) {
                grid.at(seat) = driver;
                temporary.erase(seat);
            }
        if (next != starts.end()) {
            std::set<Seat> changed;
            for (const Change &change : next->second) {
                Driver &driver = grid.at(change.seat);
                if (driver.id != change.out || temporary.count(change.seat) || !changed.insert(change.seat).second)
                    return false;
                if (change.until) {
                    returns[change.until].emplace(change.seat, driver);
                    temporary.insert(change.seat);
                }
                driver = change.in;
            }
        }
        if ((back != returns.end() || next != starts.end()) && !unique_drivers(grid))
            return false;
    }
    return true;
}

bool round_grid(const json::Array &changes, const json::Array &calendar, int round, int rounds, const Pool &pool, Grid &grid)
{
    const int historical_rounds = static_cast<int>(calendar.size());
    if (historical_rounds < 1 || historical_rounds > 64)
        return false;
    for (int at = 1; at <= historical_rounds; ++at) {
        const json::Value &race = calendar[at - 1];
        const json::Value *track = race.find("track");
        if (!integer(race["round"], at, at) || !track || (!track->is_null() && !integer(*track, 0, UINT8_MAX - 1)))
            return false;
    }
    const auto tracks = live_tracks(round, rounds);
    if (tracks.empty())
        return false;
    std::map<int, std::vector<Change>> historical;
    for (const json::Value &row : changes) {
        if (!integer(row["round"], 1, historical_rounds) ||
            !integer(row["real_round_count"], historical_rounds, historical_rounds) ||
            !integer(row["slot"], 1, 12) || !integer(row["seat"], 0, 1))
            return false;
        const int at = static_cast<int>(row["round"].as_int());
        const Seat seat{static_cast<int>(row["slot"].as_int()), static_cast<int>(row["seat"].as_int())};
        const auto out = row["out"].as_string();
        const auto in = driver(row, "in", pool);
        const auto kind = row["kind"].as_string();
        if (!grid.count(seat) || !pool.count(out) || !in || in->id == out ||
            (kind != "stand_in" && kind != "replace" && kind != "move"))
            return false;
        int until = 0;
        if (row.contains("until_round")) {
            if (kind == "replace" || !integer(row["until_round"], at + 1, historical_rounds + 1))
                return false;
            until = static_cast<int>(row["until_round"].as_int());
        } else if (kind == "stand_in") {
            return false;
        }
        if (row.contains("permanent") && (!row["permanent"].is_bool() || row["permanent"].as_bool() != (until == 0)))
            return false;
        if ((row.contains("track") && row["track"] != calendar[at - 1]["track"]) ||
            (until > 0 && until <= historical_rounds && row.contains("until_track") &&
             row["until_track"] != calendar[until - 1]["track"]))
            return false;
        historical[at].push_back({seat, out, *in, at, until, kind == "stand_in"});
    }
    Grid original = grid;
    if (!apply_changes(historical, historical_rounds, original))
        return false;

    std::map<int, std::vector<Change>> starts;
    int previous_start = 1;
    for (const auto &[historical_start, same_round] : historical) {
        const int at = std::max(previous_start, mapped_round(historical_start, calendar, tracks));
        for (Change change : same_round) {
            if (change.until) {
                const int duration = change.until - change.at;
                int back = mapped_round(change.until, calendar, tracks);
                if (back <= at)
                    back = at + std::clamp(scaled_round(duration, rounds, historical_rounds), 1, duration);
                if (change.stand_in)
                    back = std::min(back, at + duration);
                if (at < rounds)
                    back = std::min(back, rounds);
                change.until = std::max(back, at + 1);
            }
            starts[at].push_back(change);
        }
        previous_start = at;
    }
    return apply_changes(starts, round, grid);
}

std::optional<uint32_t> driver_stat(std::string_view id, const json::Value &row)
{
    const json::Value &stat = row["stat_id"];
    if (stat.is_int())
        return valid_stat(stat.as_int()) ? std::optional<uint32_t>(static_cast<uint32_t>(stat.as_int())) : std::nullopt;
    const SwoftyCareerOps *ops = career::ops();
    const auto ref = row["ref"].as_string();
    const size_t slash = ref.rfind('/');
    if (!stat.is_null() || !ops || !ops->driver_stat || slash == std::string_view::npos || ref.substr(slash + 1) != id)
        return {};
    uint32_t live = 0, owned = 0;
    const std::string label = "game/" + std::string(id);
    const bool by_label = ops->driver_stat(label.c_str(), &live) == SWOFTY_ASSET_OK;
    const bool by_owner = ops->driver_stat(std::string(ref).c_str(), &owned) == SWOFTY_ASSET_OK;
    if ((!by_label && !by_owner) || (by_label && by_owner && live != owned))
        return {};
    const uint32_t resolved = by_label ? live : owned;
    return valid_stat(resolved) ? std::optional<uint32_t>(resolved) : std::nullopt;
}

} // namespace progressive_lineup

bool progressive_catalogue_valid()
{
    using progressive_lineup::integer;
    const json::Value &catalogue = g_real;
    const auto *years = catalogue["years"].if_array();
    const auto *seasons = catalogue["seasons"].if_object();
    if (!integer(catalogue["schema_version"], 1, 1) || catalogue["data_group"].as_string() != kRealGroup ||
        !years || years->empty() || !seasons || seasons->size() != years->size())
        return false;
    int previous = 0;
    for (const auto &year : *years) {
        if (!integer(year, 1950, 2100))
            return false;
        const int current = static_cast<int>(year.as_int());
        if ((previous && current != previous + 1) || !catalogue["seasons"][std::to_string(current)].is_object())
            return false;
        previous = current;
    }
    return years->front().as_int() == g_real_first && previous == g_real_last;
}

bool progressive_lineup_matches(int year, int round, int rounds, const std::vector<RealSeat> &seats)
{
    using namespace progressive_lineup;
    const json::Value &catalogue = g_real;
    if (!progressive_catalogue_valid() ||
        round < 1 || rounds < round || rounds > 64)
        return false;
    const json::Value &season = catalogue["seasons"][std::to_string(year)];
    const auto *teams = season["teams"].if_array();
    const auto *slots = catalogue["slots"].if_array();
    const auto *people = catalogue["pool"].if_array();
    if (!teams || !slots || !people)
        return false;

    Pool pool;
    std::set<int64_t> pool_stats;
    for (const json::Value &row : *people) {
        const auto id = row["driver"].as_string();
        const auto &stat = row["stat_id"];
        if (id.empty() || !pool.emplace(id, &row).second ||
            (stat.is_int() && (!valid_stat(stat.as_int()) || !pool_stats.insert(stat.as_int()).second)) ||
            (!stat.is_int() && (!stat.is_null() || row["ref"].as_string().empty())))
            return false;
    }

    std::map<int, uint32_t> team_stats;
    std::set<uint32_t> stats;
    std::set<std::string_view> labels;
    const SwoftyCareerOps *ops = career::ops();
    for (const json::Value &slot : *slots) {
        const auto &stat = slot["team_stat_id"];
        const auto label = slot["team"].as_string();
        if (!integer(slot["slot"], 1, 12) || !stat.is_int() || !valid_stat(stat.as_int()) || label.empty())
            return false;
        const int position = static_cast<int>(slot["slot"].as_int());
        const auto known = g_real_slots.find(position);
        const ss::Team *team = g_state.team(label);
        if (known == g_real_slots.end() || known->second != label || !team || team->optional)
            return false;
        uint32_t expected_stat = static_cast<uint32_t>(team->stat), live_stat = 0;
        if (ops && ops->version >= 7 && ops->team_stat &&
            ops->team_stat(("game/" + std::string(label)).c_str(), &live_stat) == SWOFTY_ASSET_OK)
            expected_stat = live_stat;
        if (expected_stat != static_cast<uint32_t>(stat.as_int()) || !labels.insert(label).second ||
            !stats.insert(expected_stat).second || !team_stats.emplace(position, expected_stat).second)
            return false;
    }

    Grid grid;
    std::set<int> seen_slots;
    for (const json::Value &team : *teams) {
        if (!integer(team["slot"], 1, 12))
            return false;
        const int slot = static_cast<int>(team["slot"].as_int());
        const auto *drivers = team["drivers"].if_array();
        const auto kind = team["kind"].as_string();
        if (!team_stats.count(slot) || !seen_slots.insert(slot).second || !drivers)
            return false;
        if (kind == "filler" && drivers->empty())
            continue;
        if (kind != "real" || drivers->size() != 2)
            return false;
        for (const json::Value &row : *drivers) {
            const auto expected = driver(row, "driver", pool);
            if (!expected || !integer(row["position"], 0, 1) ||
                !grid.emplace(Seat{slot, static_cast<int>(row["position"].as_int())}, *expected).second)
                return false;
        }
    }
    if (seen_slots.size() != team_stats.size() || grid.size() < 16 || grid.size() != seats.size() || !unique_drivers(grid))
        return false;

    const auto *changes = season["changes"].if_array();
    if (!changes && (season.contains("changes") || year != g_real_last))
        return false;
    if (changes && !changes->empty()) {
        const auto *calendar = season["calendar"].if_array();
        const Grid base = grid;
        if (!calendar || !round_grid(*changes, *calendar, round, rounds, pool, grid))
            return false;
        // Progressive can fit the field around the player. A scheduled change
        // must not explain the player's own identity or placement.
        for (const RealSeat &seat : seats) {
            if (!seat.human)
                continue;
            const auto team = std::find_if(team_stats.begin(), team_stats.end(), [&](const auto &slot) {
                return slot.second == seat.team;
            });
            if (team == team_stats.end())
                return false;
            const Seat position{team->first, seat.seat};
            if (!base.count(position) || base.at(position) != grid.at(position))
                return false;
        }
    }

    std::map<std::pair<uint32_t, int>, std::pair<uint32_t, uint32_t>> expected;
    std::set<uint32_t> driver_stats;
    for (const auto &[seat, occupant] : grid) {
        const json::Value &person = *pool.at(occupant.id);
        const auto stat = driver_stat(occupant.id, person);
        if (!stat || (!person["stat_id"].is_int() && pool_stats.count(*stat)) || !driver_stats.insert(*stat).second ||
            known_driver(*stat) != occupant.id)
            return false;
        expected.emplace(std::pair{team_stats.at(seat.first), seat.second}, std::pair{*stat, occupant.look});
    }

    int humans = 0;
    for (const RealSeat &seat : seats) {
        const auto it = expected.find({seat.team, seat.seat});
        if (it == expected.end() || it->second != std::pair{seat.driver, seat.look} || seat.driver_key != (seat.driver << 16))
            return false;
        humans += seat.human;
        expected.erase(it);
    }
    return humans == 1;
}

// the year's real season as the market takes it
ss::RealSeason real_season_of(int year)
{
    ss::RealSeason y;
    y.year = year;
    const json::Value &sv = g_real["seasons"][std::to_string(year)];
    if (const json::Array *teams = sv["teams"].if_array())
        for (const json::Value &t : *teams) {
            auto slot = g_real_slots.find(static_cast<int>(t["slot"].as_int()));
            if (slot == g_real_slots.end())
                continue;
            const std::string &id = slot->second;
            y.names[id] = {std::string(t["name"].as_string()), std::string(t["code"].as_string())};
            if (t["pace"]["gap_pct"].is_number())
                y.gap[id] = static_cast<float>(t["pace"]["gap_pct"].as_double());
            auto &seats = y.grid[id];
            seats = {"", ""};
            if (const json::Array *drivers = t["drivers"].if_array())
                for (const json::Value &d : *drivers) {
                    int k = static_cast<int>(d["position"].as_int());
                    if (k >= 0 && k < 2)
                        seats[static_cast<size_t>(k)] = std::string(d["driver"].as_string());
                }
        }
    if (const json::Array *changes = sv["changes"].if_array())
        for (const json::Value &c : *changes) {
            auto slot = g_real_slots.find(static_cast<int>(c["slot"].as_int()));
            if (slot == g_real_slots.end())
                continue;
            ss::RealSeason::Change ch;
            ch.round = static_cast<int>(c["round"].as_int());
            ch.rounds = static_cast<int>(c["real_round_count"].as_int(24));
            ch.team = slot->second;
            ch.seat = static_cast<int>(c["seat"].as_int());
            ch.out = std::string(c["out"].as_string());
            ch.in = std::string(c["in"].as_string());
            ch.kind = std::string(c["kind"].as_string());
            ch.until = static_cast<int>(c["until_round"].as_int());
            // a change names its drivers by the season addon's label ("sw21_raikkonen"): the pool's id is the same
            y.changes.push_back(ch);
        }
    if (const json::Object *ratings = g_real["ratings"]["years"][std::to_string(year)].if_object())
        for (const auto &[id, r] : *ratings)
            y.ratings[id] = {static_cast<float>(r["experience"].as_double(60)), static_cast<float>(r["racecraft"].as_double(70)),
                             static_cast<float>(r["awareness"].as_double(70)), static_cast<float>(r["pace"].as_double(70))};
    return y;
}

// where a driver raced in a real year ("" when he didn't)
std::string real_team_of(int year, const std::string &driver)
{
    static std::map<int, std::map<std::string, std::string>> cache;
    auto &m = cache[year];
    if (m.empty()) {
        ss::RealSeason y = real_season_of(year);
        for (const auto &[team, pair] : y.grid)
            for (const std::string &id : pair)
                if (!id.empty())
                    m[id] = team;
        m[""] = ""; // the year is read
    }
    auto it = m.find(driver);
    return it == m.end() ? std::string() : it->second;
}

// how long each driver stays: his last season in the team he races for in `year` (past the data: one more)
int real_until(int year, const std::string &driver, const std::string &team)
{
    int y = year;
    while (y + 1 <= g_real_last && real_team_of(y + 1, driver) == team)
        ++y;
    return y >= g_real_last ? y + 1 : y;
}

ss::RealContext real_context(const ss::RealSeason &now, const ss::RealSeason *next)
{
    ss::RealContext ctx;
    ctx.people = real_people();
    for (const auto &[team, pair] : now.grid)
        for (const std::string &id : pair)
            if (!id.empty())
                ctx.until_now[id] = real_until(now.year, id, team);
    if (next)
        for (const auto &[team, pair] : next->grid)
            for (const std::string &id : pair)
                if (!id.empty())
                    ctx.until_next[id] = real_until(next->year, id, team);
    for (int y = g_real_first; y <= g_real_last; ++y) {
        ss::RealSeason other = real_season_of(y);
        for (const auto &[team, pair] : other.grid)
            for (const std::string &id : pair) {
                if (id.empty())
                    continue;
                if (y < now.year)
                    ctx.earlier.insert(id);
                if (next && y > next->year)
                    ctx.later.insert(id);
            }
    }
    return ctx;
}

// every driver of the real seasons is in the market from the start, with his name
void real_people_in(ss::State &st)
{
    const auto &people = real_people();
    if (const json::Array *pool = g_real["pool"].if_array())
        for (const json::Value &p : *pool) {
            std::string id(p["driver"].as_string());
            if (id.empty() || st.driver(id))
                continue;
            ss::Driver d;
            d.id = id;
            d.kind = "f1";
            auto it = people.find(id);
            d.name = it != people.end() ? it->second.name : name_from_label(id);
            d.nat = it != people.end() ? it->second.nat : "";
            d.born = it != people.end() ? it->second.born : st.year - 27;
            if (p["stat_id"].is_int())
                d.stat = static_cast<int>(p["stat_id"].as_int());
            st.drivers.emplace(id, d);
        }
}

// the real year the career is in, from the looks of the drivers on its grid (0: can't tell). 1.1.3: the look is the
// row's own field (RealSeat::look). A row without a look counts by its driver field, in case it holds the look there
// (a layout not seen yet); a row with one never does, since drivers' stat ids and looks' overlap in number
int detect_real_year()
{
    int best = 0;
    size_t best_n = 0, second_n = 0, looks_read = 0;
    for (const RealSeat &s : g_last_seats)
        looks_read += s.look != kNoLook ? 1 : 0;
    for (const auto &[year, looks] : g_real_looks) {
        size_t n = 0;
        for (const RealSeat &s : g_last_seats)
            n += looks.count(s.look != kNoLook ? s.look : s.driver);
        if (n > best_n) {
            second_n = best_n;
            best_n = n;
            best = year;
        } else if (n > second_n) {
            second_n = n;
        }
    }
    // 1.1.3 (15 Nov): a clear year only: at least 6 cars, at least 60% of the cars read, and 4 more than the next
    // year. Six for 2015, six for 2016 and eight unknown cars gave 2015 before; now the market waits for a clearer read.
    size_t cars = g_last_seats.size();
    bool clear = best_n >= 6 && best_n * 10 >= cars * 6 && best_n >= second_n + 4;
    log("[silly-season] history: the grid's looks match %d best (%zu of %zu cars; %zu look(s) read; the next year %zu)%s",
        best, best_n, cars, looks_read, second_n, clear || !best_n ? "" : ": not clear enough, the year waits");
    return clear ? best : 0;
}

// g_lock held: the market takes the real season `year` (its rounds from the game's calendar)
void start_real_season(int year, int rounds)
{
    g_state.rounds = rounds;
    ss::RealSeason now = real_season_of(year);
    bool has_next = year < g_real_last;
    ss::RealSeason next = has_next ? real_season_of(year + 1) : ss::RealSeason{};
    ss::RealContext ctx = real_context(now, has_next ? &next : nullptr);
    ss::real_season(g_state, now, has_next ? &next : nullptr, ctx);
    g_real_now = g_state.real;
    log("[silly-season] history: %d, %zu real move(s) to tell before %d, %zu mid-season change(s)%s", year, g_state.real_moves.size(),
        year + 1, g_state.real_changes.size(), has_next ? "" : "; from here on the market is Silly Season's own");
}
