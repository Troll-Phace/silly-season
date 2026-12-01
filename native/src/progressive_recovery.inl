// PC3. Build the historical metadata in an isolated state and keep the evidence
// already recorded by the addon. Enter only from idle Team HQ.

enum class ProgressiveRecovery { none, held, applied };

bool recovery_source_supported(const MarketCopy &copy)
{
    const auto &v = copy.payload;
    const auto &st = copy.st;
    if (!v["schema"].is_int() || !v["revision"].is_int() || v["revision"].as_int(-1) < 0 ||
        v["revision"].as_int() == (std::numeric_limits<int64_t>::max)() || st.progressive_recovery_revision ||
        st.verified_handoff_year || st.real || st.legacy_news ||
        (v.contains("historical_lineup_round") &&
         !progressive_lineup::integer(v["historical_lineup_round"], 1, st.rounds)) ||
        v["historical_replacement_attempt"].as_int() || v["historical_replacement_confirmed"].as_int() ||
        v["historical_lineup_diverged"].as_bool())
        return false;
    for (const char *field : {"round", "rounds", "round_base", "results_read", "key_scheme"})
        if (!v[field].is_int())
            return false;

    // from_json intentionally supplies defaults and repairs old saves. Recovery
    // requires a supported shape that round-trips without silently losing fields.
    json::Value raw = v;
    raw.erase("historical_lineup_round"); // a historical payload can have picked up the wrong mode bit
    auto canonical = json::parse(ss::dump_save(ss::to_json(st)));
    auto *news = canonical["news"].if_array();
    const auto *saved_news = v["news"].if_array();
    if (!news || !saved_news || news->size() != saved_news->size())
        return false;
    for (size_t i = 0; i < news->size(); ++i) {
        const auto &item = (*saved_news)[i];
        if (!item["title_es"].is_string() || !item["body_es"].is_string())
            return false;
        (*news)[i]["title_es"] = item["title_es"];
        (*news)[i]["body_es"] = item["body_es"];
    }
    if (raw != canonical)
        return false;

    std::set<std::string> teams, occupants;
    for (const auto &team : st.teams) {
        if (team.id.empty() || !teams.insert(team.id).second)
            return false;
        for (int seat = 0; seat < 2; ++seat) {
            const auto &id = team.seats[seat];
            if (id.empty())
                continue;
            const auto *driver = st.driver(id);
            if (!driver || driver->team != team.id || driver->seat != seat || !occupants.insert(id).second)
                return false;
        }
    }
    return std::all_of(st.drivers.begin(), st.drivers.end(), [&](const auto &entry) {
        const auto &driver = entry.second;
        return driver.team.empty() ? driver.seat == -1 : occupants.count(entry.first) != 0;
    });
}

bool recovery_market_unapplied(const ss::State &st, int year)
{
    if (st.finalised || st.observer || st.midseason_moves || !st.changes.empty() || !st.standins.empty() ||
        !st.pending.empty() || !st.seat_checks.empty() || !st.foreign_keys.empty())
        return false;
    // Honour prior decisions and any external signing already tied to this season.
    if (std::any_of(st.outside.begin(), st.outside.end(), [&](const ss::State::Outside &o) { return o.year >= year; }) ||
        std::any_of(st.history.begin(), st.history.end(), [&](const ss::Move &m) { return m.year >= year; }) ||
        std::any_of(st.awards.begin(), st.awards.end(), [&](const ss::State::Award &a) { return a.year >= year; }))
        return false;
    return std::all_of(st.deals.begin(), st.deals.end(), [&](const ss::Deal &d) {
        return d.year > st.year && d.stage != ss::Stage::official;
    }) && std::none_of(st.real_moves.begin(), st.real_moves.end(), [](const ss::State::RealMove &m) { return m.done >= 3; });
}

bool recovery_weekend_matches(const ss::State &st, const career::RoundPosition &pos)
{
    return st.season_index == pos.season_index && st.rounds == pos.rounds &&
           ((st.round == pos.round && game_data::completed_session(pos)) ||
            (st.round == pos.round - 1 && game_data::upcoming_weekend_unstarted(pos, pos.round)));
}

using RecoveryRace = std::map<uint32_t, std::pair<std::string, std::string>>; // driver key -> saved label and constructor

bool recovery_race_matches(const ss::State &st, const career::RoundPosition &pos, const game_data::Round &result,
                           const RealSeat &live_player, int round, RecoveryRace &race)
{
    const auto racers = game_data::weekend_race_grid(pos, round);
    if (racers.empty())
        return false;
    for (const auto &row : racers) {
        const std::string team = team_by_stat(row.team);
        const auto look = g_real_look_ids.find(row.look);
        const std::string id = row.human ? st.player : look == g_real_look_ids.end() ? known_driver(row.driver) : look->second;
        if ((row.human && row.driver_key != live_player.driver_key) || team.empty() || !st.driver(id) ||
            !race.emplace(row.driver_key, std::pair{id, team}).second)
            return false;
    }
    std::set<std::string> classified;
    const size_t index = static_cast<size_t>(round - 1);
    for (const auto &finish : result) {
        const std::pair<std::string, std::string> *identity = nullptr;
        for (const auto &[key, entrant] : race) {
            if (finish.driver_key_known ? key != finish.driver_key : (key >> 16) != finish.stat)
                continue;
            if (identity)
                return false;
            identity = &entrant;
        }
        if (!identity || !classified.insert(identity->first).second)
            return false;
        const auto &driver = *st.driver(identity->first);
        const int position = finish.position > 0 ? finish.position : -1;
        if (driver.race_pos.size() <= index || driver.race_team.size() <= index ||
            driver.race_pos[index] != position || driver.race_team[index] != identity->second)
            return false;
    }
    return std::none_of(st.drivers.begin(), st.drivers.end(), [&](const auto &entry) {
        return entry.second.race_pos.size() > index && entry.second.race_pos[index] && !classified.count(entry.first);
    });
}

bool recovery_points_match(const ss::State &st, const SeasonResults &results, const RealSeat &player,
                           const std::vector<RecoveryRace> &races)
{
    const auto &champ = st.championship;
    if (!st.round)
        return !champ.round && champ.points.empty() && champ.positions.empty() && champ.constructors.empty();
    if (!results.awards || results.awards->rounds != st.round || champ.round != st.round ||
        champ.seats.size() < races.size())
        return false;

    const auto season = game_data::current_season(st.season_index);
    std::map<uint32_t, int> stat_counts;
    for (const auto &row : results.awards->drivers)
        ++stat_counts[row.driver_stat];
    std::map<std::string, int> points, positions, constructors{{"#own", 0}};
    for (size_t i = 0; i < results.awards->drivers.size(); ++i) {
        const auto &row = results.awards->drivers[i];
        const bool needs_key = stat_counts[row.driver_stat] != 1 ||
                               (row.driver_stat == player.driver && (player.driver_key & 0xffu));
        std::optional<uint32_t> key;
        if (i < results.award_keys.size())
            key = results.award_keys[i];
        else if (needs_key && season)
            key = game_data::classified_key(season, row);
        else if (!needs_key)
            key = row.driver_stat << 16;
        if (!key || (*key >> 16) != row.driver_stat)
            return false;

        std::string id;
        for (const auto &race : races)
            if (const auto entrant = race.find(*key); entrant != race.end()) {
                if (!id.empty() && id != entrant->second.first)
                    return false;
                id = entrant->second.first;
            }
        if (id.empty() || !points.emplace(id, row.points).second)
            return false;
        if (row.position > 0)
            positions[id] = row.position;
        for (size_t r = 0; r < races.size(); ++r) {
            const int award = row.points_in(static_cast<int>(r) + 1);
            if (!award)
                continue;
            const auto team = game_data::weekend_team(season, r, *key);
            const auto stored = champ.seats[r].find(id);
            if (!team || (stored == champ.seats[r].end()) || stored->second.empty() || team_by_stat(*team) != stored->second)
                return false;
            constructors[stored->second] += award;
        }
    }
    return points == champ.points && positions == champ.positions && constructors == champ.constructors;
}

bool recovery_results_match(const ss::State &st, const career::RoundPosition &pos, const RealSeat &player)
{
    if (!recovery_weekend_matches(st, pos) || st.round >= st.rounds || st.round_base != 0 || st.results_read != st.round ||
        st.result_keys.size() != static_cast<size_t>(st.results_read) || st.key_scheme != 2)
        return false;
    const auto counted = st.counted.find(st.season_index);
    if (counted != st.counted.end() && counted->second != std::string(static_cast<size_t>(st.round), 't'))
        return false;
    if (!st.round)
        return recovery_points_match(st, {}, player, {});
    if (counted == st.counted.end())
        return false;
    const auto results = read_raw_season_results();
    if (!results.read || (results.awards && results.awards->season_index != st.season_index) ||
        results.rounds.size() < st.result_keys.size() || results.sessions.size() < st.result_keys.size())
        return false;
    const auto calendar = game_data::calendar_progress(pos);
    std::vector<RecoveryRace> races(static_cast<size_t>(st.round));
    for (int i = 0; i < st.round; ++i) {
        const auto completed = game_data::completed_session(calendar, i + 1);
        if (!completed || results.sessions[i] != completed || st.result_keys[i] != round_key(results.rounds[i]) ||
            !recovery_race_matches(st, pos, results.rounds[i], player, i + 1, races[i]))
            return false;
    }
    return recovery_points_match(st, results, player, races);
}

bool build_recovery_candidate(const MarketCopy &original, const std::vector<RealSeat> &seats, int year, int weekend,
                              std::string &candidate)
{
    const auto &saved = original.st;
    ss::State plan = saved;
    real_people_in(plan);
    const auto now = real_season_of(year);
    const auto next = real_season_of(year + 1);
    if (now.grid.empty() || next.grid.empty())
        return false;
    ss::real_season(plan, now, &next, real_context(now, &next));
    for (auto &move : plan.real_moves) {
        if (saved.round >= move.talks_at)
            move.done = 2;
        else if (saved.round >= move.rumour_at)
            move.done = 1;
    }
    for (auto &change : plan.real_changes)
        change.told = change.round <= weekend;

    // Map exactly the snapshot already verified by the catalogue. Preserve the
    // saved human identity even when the same stat is used by an AI seat.
    std::map<std::string, std::pair<std::string, int>, std::less<>> driver_seats;
    std::map<std::string, std::array<std::string, 2>, std::less<>> team_seats;
    for (const auto &row : seats) {
        const std::string team = team_by_stat(row.team);
        const std::string id = row.human && (row.driver_key & 0xffu) == 1 ? "player" : known_driver(row.driver);
        if (team.empty() || id.empty() || !saved.team(team) || !driver_seats.emplace(id, std::pair{team, row.seat}).second)
            return false;
        if (row.human) {
            const auto *driver = saved.driver(saved.player);
            const auto *entry = saved.team(saved.player_team);
            if (!progressive_lineup::core_player_matches(row) || id != saved.player || team != saved.player_team ||
                !driver || driver->team != team || driver->seat != row.seat || !entry || entry->seats[row.seat] != id)
                return false;
        }
        if (const auto *driver = saved.driver(id); driver && (driver->retired || driver->retiring || driver->released))
            return false;
        team_seats[team][row.seat] = id;
    }

    std::set<std::string> needed;
    for (const auto &[id, position] : driver_seats) needed.insert(id);
    for (const auto &move : plan.real_moves) needed.insert(move.driver);
    for (const auto &change : plan.real_changes) {
        needed.insert(change.out);
        needed.insert(change.in);
    }
    for (const auto &[team, pair] : plan.real_next)
        needed.insert(pair.begin(), pair.end());
    needed.erase("");

    auto raw = original.payload;
    const auto revision = static_cast<int64_t>(saved.revision + 1);
    raw["revision"] = revision;
    raw["progressive_recovery_revision"] = revision;
    raw["year"] = year;
    raw["real"] = true;
    raw["historical_lineup_round"] = weekend;
    if (saved.round)
        raw["historical_replacement_attempt"] = saved.round;
    raw["deals"] = json::Value::array();
    raw["next_grid"] = json::Value::object();
    if (saved.preview_year == saved.year)
        raw["preview_year"] = year;
    if (saved.talents_year == saved.year)
        raw["talents_year"] = year;

    const auto modeled = ss::to_json(plan);
    for (const char *key : {"real_moves", "real_changes", "real_next"})
        raw[key] = modeled[key];
    for (const auto &id : needed) {
        if (saved.driver(id))
            continue;
        if (!plan.driver(id))
            return false;
        raw["drivers"][id] = modeled["drivers"][id];
    }
    for (auto &[id, driver] : *raw["drivers"].if_object()) {
        const auto place = driver_seats.find(id);
        if (place == driver_seats.end()) {
            driver.erase("team");
            driver["seat"] = -1;
        } else {
            driver["team"] = place->second.first;
            driver["seat"] = place->second.second;
        }
    }
    for (auto &team : *raw["teams"].if_array()) {
        const std::string id(team["id"].as_string());
        const auto *historical = plan.team(id);
        if (!historical)
            return false;
        team["name"] = historical->name;
        team["code"] = historical->code;
        team["performance"] = historical->performance;
        team["seat0"] = team_seats[id][0];
        team["seat1"] = team_seats[id][1];
        if (historical->optional)
            team["active"] = !team_seats[id][0].empty() || !team_seats[id][1].empty();
    }
    // New floats from the catalogue use the same compact representation as the
    // market. Existing JSON values are carried through unchanged.
    candidate = ss::dump_save(raw);
    return true;
}

ProgressiveRecovery recover_progressive_market(const std::optional<career::RoundPosition> &pos, std::string &reason)
{
    if (!pos || !g_hub_idle || progressive.fresh || g_progressive_save_conflict ||
        progressive_identity(g_state.career) != ProgressiveIdentity::slot || g_state.career != progressive.owner ||
        progressive.year < g_real_first || progressive.year >= g_real_last || progressive.season != pos->season_index ||
        (!g_progressive_restore_pending && (g_state.season_index < 0 || g_state.real)))
        return ProgressiveRecovery::none;

    const auto hold = [&](const char *why) {
        reason = why;
        return ProgressiveRecovery::held;
    };
    const std::string owner = progressive.owner;
    const int year = progressive.year;
    const auto entity = progressive.entity;
    const auto bound = [&]() {
        const auto calendar = career::current_round();
        return g_loaded && g_real_career && g_hub_idle && progressive.owner == owner && career::saves::current() == owner &&
               progressive.year == year && progressive.season == pos->season_index && entity &&
               progressive.entity == entity && entity == reinterpret_cast<uintptr_t>(career::entity()) && calendar &&
               calendar->season_index == pos->season_index && calendar->round == pos->round && calendar->rounds == pos->rounds;
    };
    if (!bound() || pos->season_index < 0 || pos->round < 1 || pos->round > pos->rounds || !progressive_catalogue_valid())
        return hold("market recovery needs the identified career and its calendar");

    auto copies = read_market_snapshot(owner, true);
    if (copies.invalid || copies.unreadable || !copies.data.ok || !copies.store.ok || copies.data.version != 1)
        return hold("market recovery needs both readable addon copies");
    const MarketCopy *original = &copies.data;
    const MarketCopy *interrupted = nullptr;
    if (copies.data.payload != copies.store.payload) {
        if (is_recovery_checkpoint(copies.data) && copies.data.st.revision == copies.store.st.revision + 1) {
            original = &copies.store;
            interrupted = &copies.data;
        } else if (is_recovery_checkpoint(copies.store) && copies.store.st.revision == copies.data.st.revision + 1) {
            interrupted = &copies.store;
        } else {
            return hold("market recovery found differing addon copies");
        }
    }
    const auto &saved = original->st;
    const auto baseline_year = g_baseline["careers"][kRealGroup]["year"].as_int();
    if (saved.real || (saved.year != baseline_year && saved.year != year) ||
        !recovery_source_supported(*original) || !recovery_market_unapplied(saved, year))
        return hold("market recovery found unsupported saved data or earlier transfer activity");

    std::vector<RealSeat> seats;
    if (!read_real_grid(seats, reason) || !progressive_lineup_matches(year, pos->round, pos->rounds, seats))
        return hold("market recovery needs the verified historical lineup for this weekend");
    if (!progressive_opening_grid_valid(year + 1))
        return hold("market recovery needs the complete following season's grid");
    const auto player = std::find_if(seats.begin(), seats.end(), [](const RealSeat &seat) { return seat.human; });
    if (!recovery_results_match(saved, *pos, *player))
        return hold("market recovery cannot verify the saved rounds and points against the calendar and results");
    std::string candidate;
    if (!build_recovery_candidate(*original, seats, year, pos->round, candidate))
        return hold("market recovery cannot match the saved player and seats");
    auto recovered = json::parse(candidate, json::ParseOptions::strict());
    ss::State ready;
    if (!ss::from_json(ready, recovered) || (interrupted && interrupted->payload != recovered))
        return hold("market recovery cannot validate the proposed correction");
    const auto still_current = [&]() {
        std::vector<RealSeat> latest;
        std::string why;
        return bound() && recovery_weekend_matches(saved, *pos) && read_real_grid(latest, why, false) &&
               same_race_grid(seats, latest) && progressive_lineup::core_player_matches(*player) && bound();
    };
    if (!persist_progressive_recovery(owner, copies, *original, candidate, still_current))
        return hold("market recovery could not verify both saved copies");

    g_state = std::move(ready);
    ss::refresh_from_baseline(g_state, g_baseline);
    real_people_in(g_state);
    g_progressive_restore_pending = false;
    ++g_saves_written;
    log("[silly-season] career %s: recovered historical %d market at round %d (revision %llu)",
        owner.c_str(), g_state.year, g_state.round, static_cast<unsigned long long>(g_state.revision));
    return ProgressiveRecovery::applied;
}

bool show_recovery_checkpoint(const career::RoundPosition &pos, const VerifiedProgressiveLineup &verified,
                              const ss::Settings &s)
{
    if (!g_state.progressive_recovery_revision || g_state.progressive_recovery_revision != g_state.revision ||
        verified.replay_round || verified.round != g_state.historical_lineup_round ||
        !market_lineup_matches(verified.seats))
        return false;
    const auto player = std::find_if(verified.seats.begin(), verified.seats.end(), [](const RealSeat &seat) { return seat.human; });
    if (player == verified.seats.end() || !recovery_results_match(g_state, pos, *player) ||
        !sync_real_grid(&verified.seats, true))
        return false;

    // An unchanged checkpoint can be displayed without refreshing saved mails,
    // replaying news, or rewriting the revision on reload. Any new result or
    // lineup follows the regular Team HQ path.
    ss::localize(g_state, s.lang != "en");
    g_state.player_name = s.lang == "en" ? "You" : "Tú";
    if (!progressive.recovery_display_ready) {
        progressive.recovery_display_ready = true;
        g_saved_career = g_state.career;
        g_saved_text = ss::dump_save(ss::to_json(g_state));
        g_saved_changes = g_lock.changes.load();
    }
    g_round_seen = pos.season_index * 100 + pos.round;
    update_overlay(s, false);
    return true;
}

bool recovery_checkpoint_changed(const career::RoundPosition &pos)
{
    if (!g_state.progressive_recovery_revision || g_state.progressive_recovery_revision != g_state.revision)
        return false;
    std::vector<RealSeat> latest;
    std::string reason;
    return !recovery_weekend_matches(g_state, pos) || !read_real_grid(latest, reason, false) ||
           !same_race_grid(latest, g_last_seats);
}
