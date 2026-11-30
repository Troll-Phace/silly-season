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
};
using Round = std::vector<Finish>;

// the current season of the loaded career's championship
uintptr_t current_season()
{
    uintptr_t e = reinterpret_cast<uintptr_t>(career::entity());
    uintptr_t champ = e ? ptr(e + 0x1058) : 0;
    if (!champ)
        return 0;
    uintptr_t sb = ptr(champ + 0x548), se = ptr(champ + 0x550);
    size_t seasons = count(sb, se, 0x10, 64);
    uint32_t index = u32(champ + 0x560);
    if (!seasons || index >= seasons)
        return 0;
    uintptr_t season = ptr(sb + index * 0x10 + 8);
    // a season holds its weekends (+0x288/+0x290): one without any is not a season
    if (!season || !count(ptr(season + 0x288), ptr(season + 0x290), 8, 64))
        return 0;
    return season;
}

// one round's race: the session of the round with the most classified drivers (the race; qualifying, when
// the round holds one too, has the same count, so the last of equals wins). 1: read, 0: not run yet, -1: bad
int read_round(uintptr_t round, Round &out, std::string &why)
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
    uintptr_t rb = ptr(best + 8);
    for (size_t i = 0; i < best_n; ++i) {
        uintptr_t at = rb + i * 0x10;
        uint32_t key = u32(at);
        int pos = i32(at + 4);
        if (pos < 0 || pos >= 30 || !seen.insert(pos).second) {
            why = "positions that don't add up";
            out.clear();
            return -1;
        }
        out.push_back({key >> 16, pos + 1, u32(at + 0xc), key & 0xffff00ffu});
    }
    return 1;
}

// 1.1.52: the same rounds from the launcher's own standings call (career::standings(), career ops 8, launcher 1.10.0),
// the Addon Browser's rule being the launcher's APIs first. Each round's race is the results session with the most
// classified drivers, the last of equals in the game's order (qualifying, when the round lists one, has as many), as
// read_round() does. 1: read, 0: the call isn't there (an older core, an unproven build, off the flow thread), -1: bad
int read_results_api(std::vector<Round> &rounds, std::string &why, const std::optional<career::Standings> &s)
{
    rounds.clear();
    if (!s)
        return 0;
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
                  std::vector<uint32_t> *keys = nullptr)
{
    // 1.1.52: the launcher's call first; the game's own layout only on a core without it
    auto standings = career::standings();
    int api = read_results_api(rounds, why, standings);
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
    for (size_t r = 0; r < n; ++r) {
        Round round;
        std::string w;
        int got = read_round(rb + r * 0x20, round, w);
        if (got == 0)
            break; // the first round not run yet: the season so far ends here
        if (got < 0) {
            why = "round " + std::to_string(r + 1) + ": " + w;
            if (awards) *awards = read_awards(season, rounds, keys);
            rounds.clear();
            return false;
        }
        rounds.push_back(std::move(round));
    }
    if (awards) *awards = read_awards(season, rounds, keys);
    return true;
}

struct Meeting {
    uint32_t id = 0, team = 0, reason = 0; // team: the stat id
};

// the player's current secret meeting with another team, when the game has one on his calendar
bool read_meeting(uint32_t player_stat, Meeting &out)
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
        if (!dm || (u32(dm + 0x40) >> 16) != player_stat)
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
