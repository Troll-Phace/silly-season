// 1.1.0 phase 1: the season the game really ran. Race results come from the current season's standings
// (F1SeasonStandings, embedded in Season at +0x2a8: results rounds at +0xd0), the player's secret meetings
// from the contracts manager. Layouts: the SDK's game headers, marked experimental; the core's own standings
// code reads the same chain (CareerEntity +0x1058 -> Championship, its seasons as {allocator, Season *}).
// Every read is guarded and validated; anything that doesn't look right is left out and the market goes on
// as before (a simulated race, the round from the game's calendar). Included by plugin.cpp after probe.inl.

namespace game_data {

using probe::count;
using probe::i32;
using probe::ptr;
using probe::u32;
using probe::u8;

struct Finish {
    uint32_t stat = 0; // the driver's stat id
    int position = 0;  // 1.., 0 when not classified
    uint32_t status = 0; // 1.1.3: the record's last word (+0xc): logged per round, its meaning still to be seen in game
    uint32_t driver_key = 0;
    bool driver_key_known = false; // the stock driver with stat zero also has key zero
};
using Round = std::vector<Finish>;

// the current season of the loaded career's championship
uintptr_t current_season(std::optional<int> expected_index = {})
{
    uintptr_t e = reinterpret_cast<uintptr_t>(career::entity());
    uintptr_t champ = e ? ptr(e + 0x1058) : 0;
    if (!champ)
        return 0;
    uintptr_t sb = ptr(champ + 0x548), se = ptr(champ + 0x550);
    size_t seasons = count(sb, se, 0x10, 64);
    uint32_t index = u32(champ + 0x560);
    if (!seasons || index >= seasons || (expected_index && index != static_cast<uint32_t>(*expected_index)))
        return 0;
    uintptr_t season = ptr(sb + index * 0x10 + 8);
    // a season holds its weekends (+0x288/+0x290): one without any is not a season
    if (!season || !count(ptr(season + 0x288), ptr(season + 0x290), 8, 64))
        return 0;
    return season;
}

struct CalendarProgress {
    uintptr_t weekends = 0;
    int round = 0;
};

CalendarProgress calendar_progress(const career::RoundPosition &pos)
{
    if (pos.round < 1 || pos.round > pos.rounds || pos.rounds > 64)
        return {};
    const uintptr_t season = current_season(pos.season_index);
    if (!season) return {};
    const uintptr_t weekends = ptr(season + 0x288);
    uint32_t cursor;
    if (count(weekends, ptr(season + 0x290), 8, 64) != size_t(pos.rounds) ||
        !rows::copy(&cursor, season + 0x2a0, sizeof cursor) || cursor >= uint32_t(pos.rounds))
        return {};
    const int round = static_cast<int>(cursor) + 1;
    if (round != pos.round && round != pos.round - 1)
        return {};
    return {weekends, round};
}

// A reload at a finished weekend can precede the calendar advancing to the next GP.
std::optional<uint32_t> completed_session(const CalendarProgress &calendar, int round)
{
    if (!calendar.weekends || round < 1 || round > calendar.round)
        return {};
    const uintptr_t weekend = ptr(calendar.weekends + (round - 1) * 8);
    if (!weekend || !u32(weekend + 0x23c)) return {};
    const uintptr_t sessions = ptr(weekend + 0x220);
    const size_t n = count(sessions, ptr(weekend + 0x228), 0xa0, 16);
    uint32_t current;
    if (!n || !rows::copy(&current, weekend + 0x238, sizeof current) || current != n - 1)
        return {};
    for (size_t i = 0; i < n; ++i)
        if (!u32(sessions + i * 0xa0 + 0x10)) return {};
    uint32_t id;
    if (!rows::copy(&id, sessions + current * 0xa0 + 8, sizeof id)) return {};
    return id;
}

std::optional<uint32_t> completed_session(const career::RoundPosition &pos, int round = 0)
{
    return completed_session(calendar_progress(pos), round ? round : pos.round);
}

bool upcoming_weekend_unstarted(const career::RoundPosition &pos, int round)
{
    const auto calendar = calendar_progress(pos);
    if (!calendar.weekends || round < pos.round || round > pos.round + 1 || round > pos.rounds)
        return false;
    if (round > calendar.round && !completed_session(calendar, round - 1))
        return false;
    const uintptr_t weekend = ptr(calendar.weekends + (round - 1) * sizeof(uintptr_t));
    uint32_t progress, current;
    if (!weekend || !rows::copy(&progress, weekend + 0x23c, sizeof progress) || progress ||
        !rows::copy(&current, weekend + 0x238, sizeof current) || current)
        return false;
    const uintptr_t sessions = ptr(weekend + 0x220);
    const size_t n = count(sessions, ptr(weekend + 0x228), 0xa0, 16);
    if (!n)
        return false;
    for (size_t i = 0; i < n; ++i) {
        uint32_t completed;
        if (!rows::copy(&completed, sessions + i * 0xa0 + 0x10, sizeof completed) || completed)
            return false;
    }
    return true;
}

// The weekend's GP has its own participant list, independently of the current career rows.
std::vector<RealSeat> weekend_race_grid(const career::RoundPosition &pos, int round)
{
    const auto calendar = calendar_progress(pos);
    if (!calendar.weekends || round < 1 || round > pos.rounds || round > pos.round + 1)
        return {};
    const uintptr_t weekend = ptr(calendar.weekends + (round - 1) * sizeof(uintptr_t));
    if (!weekend)
        return {};
    const uintptr_t sessions = ptr(weekend + 0x220);
    const size_t session_count = count(sessions, ptr(weekend + 0x228), 0xa0, 16);
    if (!session_count)
        return {};
    const uintptr_t race = sessions + (session_count - 1) * 0xa0;
    const uint32_t type = u32(race + 0x08);
    if (type < 15 || type > 17)
        return {};
    const uintptr_t begin = ptr(race + 0x20), end = ptr(race + 0x28);
    const size_t entrants_count = count(begin, end, rows::kSize, 26);
    if (entrants_count < 16)
        return {};
    const uintptr_t entity = reinterpret_cast<uintptr_t>(career::entity());
    const uintptr_t live_begin = entity ? ptr(entity + rows::kEntrantsBegin) : 0;
    const uintptr_t live_end = entity ? ptr(entity + rows::kEntrantsEnd) : 0;
    if (!live_begin || live_end <= live_begin || (begin < live_end && end > live_begin))
        return {}; // a view into the career table is not independent evidence

    std::vector<uint8_t> records(entrants_count * rows::kSize);
    if (!rows::copy(records.data(), begin, records.size()))
        return {};
    std::vector<RealSeat> grid;
    std::set<std::pair<uint32_t, int>> seen;
    int humans = 0;
    for (size_t off = 0; off < records.size(); off += rows::kSize) {
        const uint32_t driver = rows::at<uint32_t>(records, off + rows::kDriver);
        const uint32_t team = rows::at<uint32_t>(records, off + rows::kTeam);
        const uint32_t vehicle = rows::at<uint32_t>(records, off + rows::kVehicle);
        const uint32_t look_key = rows::at<uint32_t>(records, off + rows::kLook);
        const uint32_t ordinal = rows::at<uint32_t>(records, off + rows::kOrdinal);
        const uint16_t position = rows::at<uint16_t>(records, off + rows::kPosition);
        if ((team & 0xffff0000u) == rows::kNoKey || (vehicle & 0xffff0000u) == rows::kNoKey ||
            !(position >> 8) || (position & 0xff) > 1)
            return {};
        const uint32_t look = (look_key & 0xffffu) == 0 && (look_key & 0xffff0000u) != rows::kNoKey
                                  ? look_key >> 16 : kNoLook;
        RealSeat seat{driver >> 16, team >> 16, position & 0xff, (ordinal & rows::kHumanBit) != 0, look,
                      driver & 0xffff00ffu, vehicle};
        if (!seen.emplace(seat.team, seat.seat).second)
            return {};
        humans += seat.human;
        grid.push_back(seat);
    }
    return humans == 1 ? grid : std::vector<RealSeat>{};
}

// one round's race: the session of the round with the most classified drivers (the race; qualifying, when
// the round holds one too, has the same count, so the last of equals wins). 1: read, 0: not run yet, -1: bad
int read_round(uintptr_t round, Round &out, std::string &why, std::optional<uint32_t> session_id = {},
               std::optional<uint32_t> *selected = nullptr)
{
    out.clear();
    uintptr_t sb = ptr(round + 8), se = ptr(round + 16);
    size_t sessions = sb == se ? 0 : count(sb, se, 0x28, 16);
    if (!sessions)
        return sb == se ? 0 : (why = "a round without readable sessions", -1);
    uintptr_t best = 0;
    size_t best_n = 0;
    for (size_t k = 0; k < sessions; ++k) {
        uintptr_t s = sb + k * 0x28;
        if (session_id && u32(s + 0x20) != *session_id)
            continue;
        if (session_id && best)
            return -1;
        size_t n = count(ptr(s + 8), ptr(s + 16), 0x10, 64);
        if (n >= best_n) {
            best_n = n;
            best = s;
        }
    }
    if (best_n == 0)
        return 0;
    if (best_n < 10 || best_n > 30) {
        why = std::to_string(best_n) + " classified cars";
        return -1;
    }
    // the game counts positions from 0: the winner's record says 0 (seen in game, 9 Nov: Norris 0 with 25 points)
    std::set<int> seen;
    std::set<uint32_t> driver_keys;
    uintptr_t rb = ptr(best + 8);
    for (size_t i = 0; i < best_n; ++i) {
        uintptr_t at = rb + i * 0x10;
        uint32_t record[4];
        if (!rows::copy(record, at, sizeof record)) {
            why = "unreadable classification";
            out.clear();
            return -1;
        }
        uint32_t key = record[0];
        int pos = static_cast<int32_t>(record[1]);
        if (pos < 0 || pos >= 30 || !seen.insert(pos).second || !driver_keys.insert(key & 0xffff00ffu).second) {
            why = "duplicate driver keys or invalid positions";
            out.clear();
            return -1;
        }
        out.push_back({key >> 16, pos + 1, record[3], key & 0xffff00ffu, true});
    }
    uint32_t id;
    if (selected && rows::copy(&id, best + 0x20, sizeof id)) *selected = id;
    return 1;
}

// 1.1.52: the same rounds from the launcher's own standings call (career::standings(), career ops 8, launcher 1.10.0),
// the Addon Browser's rule being the launcher's APIs first. Each round's race is the results session with the most
// classified drivers, the last of equals in the game's order (qualifying, when the round lists one, has as many), as
// read_round() does. 1: read, 0: the call isn't there (an older core, an unproven build, off the flow thread), -1: bad
int read_results_api(std::vector<Round> &rounds, std::string &why, const std::optional<career::Standings> &s,
                     std::vector<std::optional<uint32_t>> *sessions = nullptr)
{
    rounds.clear();
    if (!s)
        return 0;
    career::State player{};
    const bool custom_player = career::state(&player) == career::Result::ok && player.loaded && player.has_player &&
                               (player.player_driver & 0xffu) == 1;
    const auto pos = career::current_round();
    const uintptr_t season = custom_player && pos && pos->season_index == s->season_index ? current_season() : 0;
    const auto calendar = pos && pos->season_index == s->season_index ? calendar_progress(*pos) : CalendarProgress{};
    const uintptr_t raw = season ? ptr(season + 0x2a8 + 0xd0) : 0;
    const size_t raw_rounds = raw ? count(raw, ptr(season + 0x2a8 + 0xd8), 0x20, 64) : 0;
    for (int r = 0; r < s->rounds; ++r) {
        // the round's results sessions in the order the drivers list them, and each one's finishes
        std::vector<uint32_t> order;
        std::map<uint32_t, Round> by_session;
        for (const career::StandingsDriver &d : s->drivers) {
            if (r >= int(d.rounds.size()))
                continue;
            for (const career::StandingsFinish &f : d.rounds[size_t(r)].finishes) {
                if (!by_session.count(f.session))
                    order.push_back(f.session);
                by_session[f.session].push_back({d.driver_stat, f.position, f.status});
            }
        }
        const Round *best = nullptr;
        uint32_t best_session = 0;
        for (uint32_t session : order)
            if (!best || by_session[session].size() >= best->size()) {
                best = &by_session[session];
                best_session = session;
            }
        const auto final_session = completed_session(calendar, r + 1);
        if (final_session && by_session.count(*final_session)) {
            best_session = *final_session;
            best = &by_session.at(best_session);
        }
        // Log the GP selection independently of the points awarded across all sessions.
        static std::set<std::string> said;
        if (order.size() > 1) {
            std::string line = "season " + std::to_string(s->season_index) + " round " + std::to_string(r + 1) + ":";
            for (uint32_t session : order)
                line += " " + std::to_string(session) + "x" + std::to_string(by_session[session].size());
            if (said.insert(line).second)
                swofty::log("[silly-season] results: %s; the race taken: session %u", line.c_str(), best_session);
        }
        if (!best || best->empty())
            break; // the first round not run yet: the season so far ends here
        if (best->size() < 10 || best->size() > 30) {
            why = "round " + std::to_string(r + 1) + ": " + std::to_string(best->size()) + " classified cars";
            rounds.clear();
            return -1;
        }
        std::set<int> seen;
        for (const Finish &f : *best)
            if (f.position < 1 || f.position > 30 || !seen.insert(f.position).second) {
                why = "round " + std::to_string(r + 1) + ": positions that don't add up";
                rounds.clear();
                return -1;
            }
        Round round = *best;
        std::sort(round.begin(), round.end(), [](const Finish &a, const Finish &b) { return a.position < b.position; });
        // The SDK omits driver domains. Join only identical classifications from the same season, round and session.
        if (static_cast<size_t>(r) < raw_rounds) {
            Round keyed;
            std::string detail;
            if (read_round(raw + r * 0x20, keyed, detail, best_session) == 1 && keyed.size() == round.size()) {
                std::sort(keyed.begin(), keyed.end(), [](const Finish &a, const Finish &b) { return a.position < b.position; });
                if (std::equal(keyed.begin(), keyed.end(), round.begin(), [](const Finish &a, const Finish &b) {
                        return a.position == b.position && a.stat == b.stat;
                    })) {
                    for (size_t i = 0; i < round.size(); ++i) {
                        round[i].driver_key = keyed[i].driver_key;
                        round[i].driver_key_known = true;
                    }
                }
            }
        }
        if (sessions) sessions->push_back(best_session);
        rounds.push_back(std::move(round));
    }
    return 1;
}

inline const char *g_results_route = "none"; // which way the last read went, for the log

// The launcher exposes stat ids. When two entrants share one, join their classified
// finishes to the game's same round/session/position to recover the domain as well.
std::optional<uint32_t> classified_key(uintptr_t season, const career::StandingsDriver &driver)
{
    uintptr_t rb = ptr(season + 0x2a8 + 0xd0);
    size_t nr = count(rb, ptr(season + 0x2a8 + 0xd8), 0x20, 64);
    std::optional<uint32_t> key;
    for (size_t r = 0; r < nr && r < driver.rounds.size(); ++r) {
        uintptr_t sb = ptr(rb + r * 0x20 + 8);
        size_t ns = count(sb, ptr(rb + r * 0x20 + 16), 0x28, 16);
        for (size_t s = 0; s < ns; ++s) {
            uintptr_t session = sb + s * 0x28;
            uint32_t sid = u32(session + 0x20);
            uintptr_t begin = ptr(session + 8);
            size_t n = count(begin, ptr(session + 16), 0x10, 64);
            for (const auto &finish : driver.rounds[r].finishes) {
                if (finish.session != sid) continue;
                for (size_t i = 0; i < n; ++i) {
                    uint32_t record[2];
                    if (!rows::copy(record, begin + i * 0x10, sizeof record)) return {};
                    if (record[0] >> 16 != driver.driver_stat || record[1] != uint32_t(finish.position - 1)) continue;
                    uint32_t found = record[0] & 0xffff00ffu;
                    if (key && *key != found) return {};
                    key = found;
                }
            }
        }
    }
    return key;
}

// Recover an omitted historical team from this weekend's own participant lists.
// If sessions disagree, a single team's share of the combined round award is unknown.
std::optional<uint32_t> weekend_team(uintptr_t season, size_t round, uint32_t key)
{
    uintptr_t wb = ptr(season + 0x288);
    if (round >= count(wb, ptr(season + 0x290), 8, 64)) return {};
    uintptr_t weekend = ptr(wb + round * 8);
    if (!weekend) return {};
    uintptr_t sb = ptr(weekend + 0x220);
    size_t ns = count(sb, ptr(weekend + 0x228), 0xa0, 32);
    std::optional<uint32_t> team;
    for (size_t s = 0; s < ns; ++s) {
        uintptr_t session = sb + s * 0xa0, begin = ptr(session + 0x20);
        size_t n = count(begin, ptr(session + 0x28), rows::kSize, rows::kMaxRows);
        for (size_t i = 0; i < n; ++i) {
            uint32_t fields[4]; // driver, look, team, vehicle
            uintptr_t entrant = begin + i * rows::kSize;
            if (!rows::copy(fields, entrant + rows::kDriver, sizeof fields)) return {};
            if ((fields[0] & 0xffff00ffu) != key || fields[2] >> 16 == 0x3fff || fields[3] >> 16 == 0x3fff) continue;
            uint32_t found = fields[2] >> 16;
            if (team && *team != found) return {};
            team = found;
        }
    }
    return team;
}

// Award records are {driver key, signed points}, grouped by session inside each weekend.
// Read the complete table before publishing anything. An unreadable span is not a zero award.
std::optional<career::Standings> read_awards(uintptr_t season, const std::vector<Round> &classified,
                                            std::vector<uint32_t> *keys = nullptr)
{
    const uintptr_t table = season + 0x2a8;
    struct Span { uintptr_t begin, end; };
    auto span = [](uintptr_t at, size_t stride, size_t limit, Span &out, size_t &n) {
        if (!rows::copy(&out, at, sizeof out)) return false;
        n = count(out.begin, out.end, stride, limit);
        return n || out.begin == out.end;
    };
    Span rounds;
    size_t nr;
    if (!span(table + 0x20, 0x20, 64, rounds, nr) || !nr) return {};
    career::Standings out;
    uintptr_t entity = reinterpret_cast<uintptr_t>(career::entity());
    out.season_index = static_cast<int>(u32(ptr(entity + 0x1058) + 0x560));
    std::map<uint32_t, career::StandingsDriver> drivers;
    for (size_t r = 0; r < nr; ++r) {
        Span sessions;
        size_t ns;
        if (!span(rounds.begin + r * 0x20 + 8, 0x28, 16, sessions, ns)) return {};
        for (size_t s = 0; s < ns; ++s) {
            Span records;
            size_t n;
            if (!span(sessions.begin + s * 0x28 + 8, 8, 128, records, n)) return {};
            std::set<uint32_t> seen;
            for (size_t i = 0; i < n; ++i) {
                struct Award { uint32_t key; int32_t points; } a;
                if (!rows::copy(&a, records.begin + 8 * i, sizeof a) ||
                    a.points < -1000 || a.points > 1000 || !seen.insert(a.key & 0xffff00ffu).second) return {};
                auto &d = drivers[a.key & 0xffff00ffu];
                d.rounds.resize(r + 1);
                d.rounds[r].points += a.points;
                d.points += a.points;
                out.rounds = static_cast<int>(r + 1);
            }
        }
    }
    if (drivers.empty()) return {};
    for (const auto &round : classified)
        for (const Finish &f : round) drivers.try_emplace(f.driver_key);
    if (keys) keys->clear();
    for (auto &[key, d] : drivers) {
        d.driver_stat = key >> 16;
        if (keys) keys->push_back(key);
        out.drivers.push_back(std::move(d));
    }
    return out;
}

// every round the season has run so far; false when the standings can't be read or don't look right
bool read_results(std::vector<Round> &rounds, std::string &why, std::optional<career::Standings> *awards = nullptr,
                  std::vector<uint32_t> *keys = nullptr, std::vector<std::optional<uint32_t>> *sessions = nullptr)
{
    if (sessions) sessions->clear();
    // 1.1.52: the launcher's call first; the game's own layout only on a core without it
    auto standings = career::standings();
    int api = read_results_api(rounds, why, standings, sessions);
    if (awards) {
        if (standings) {
            // Some cores include empty future weekends. Only a published result or award establishes a round.
            int last = 0;
            for (const auto &d : standings->drivers)
                for (int r = 0; r < standings->rounds && r < static_cast<int>(d.rounds.size()); ++r)
                    if (d.rounds[r].points || !d.rounds[r].finishes.empty()) last = std::max(last, r + 1);
            standings->rounds = last;
        }
        *awards = std::move(standings);
    }
    if (api != 0) {
        g_results_route = "the launcher's standings";
        return api > 0;
    }
    g_results_route = "the game's standings (an older launcher)";
    rounds.clear();
    uintptr_t season = current_season();
    if (!season) {
        why = "no current season";
        return false;
    }
    uintptr_t st = season + 0x2a8; // F1SeasonStandings
    uintptr_t rb = ptr(st + 0xd0), re = ptr(st + 0xd8);
    size_t n = re == rb ? 0 : count(rb, re, 0x20, 64);
    if (re != rb && !n) {
        why = "the results don't look like rounds";
        return false;
    }
    const auto pos = career::current_round();
    const auto calendar = pos ? calendar_progress(*pos) : CalendarProgress{};
    for (size_t r = 0; r < n; ++r) {
        Round round;
        std::string w;
        std::optional<uint32_t> selected;
        int got = 0;
        if (const auto final_session = completed_session(calendar, static_cast<int>(r + 1)))
            got = read_round(rb + r * 0x20, round, w, final_session, &selected);
        if (!got)
            got = read_round(rb + r * 0x20, round, w, {}, &selected);
        if (got == 0)
            break; // the first round not run yet: the season so far ends here
        if (got < 0) {
            why = "round " + std::to_string(r + 1) + ": " + w;
            if (awards) *awards = read_awards(season, rounds, keys);
            rounds.clear();
            return false;
        }
        if (sessions) sessions->push_back(selected);
        rounds.push_back(std::move(round));
    }
    if (awards) *awards = read_awards(season, rounds, keys);
    return true;
}

struct Meeting {
    uint32_t id = 0, team = 0, reason = 0; // team: the stat id
};

// the player's current secret meeting with another team, when the game has one on his calendar
bool read_meeting(uint32_t player_key, Meeting &out)
{
    void *c = career::component("DriverCareerContractsManagerComponent");
    if (!c)
        c = career::component("k_Career_DriverCareerContractsManagerComponentDesc");
    if (!c)
        return false;
    uintptr_t comp = reinterpret_cast<uintptr_t>(c);
    uintptr_t mb = ptr(comp + 0x3a8), me = ptr(comp + 0x3b0);
    size_t m = count(mb, me, 0x10, 64);
    for (size_t i = 0; i < m; ++i) {
        uintptr_t dm = ptr(mb + i * 0x10 + 8); // DriverSecretMeetings
        uint32_t driver = 0;
        if (!dm || !rows::copy(&driver, dm + 0x40, sizeof driver) || (driver & 0xffff00ffu) != player_key)
            continue;
        uintptr_t cur = ptr(dm + 0x18); // SecretMeeting {id, reason +0x14, team +0x20}
        if (!cur)
            return false;
        uint32_t team = u32(cur + 0x20);
        out = {u32(cur), team >= 0x10000 ? team >> 16 : team, u8(cur + 0x14)};
        if (!out.team || out.team >= 0x3fff)
            return false;
        // the game's meeting ids can be 0 (seen in game, 9 Nov): the meeting is told apart by its team,
        // its reason and the two words before the team (+0x18, +0x1c), never 0
        out.id = (out.team << 20) ^ (out.reason << 16) ^ (u32(cur + 0x18) << 4) ^ u32(cur + 0x1c) ^ u32(cur) ^ 0x5e5e0001u;
        return true;
    }
    return false;
}

} // namespace game_data
