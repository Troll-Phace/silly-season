// Included after the save readers in plugin.cpp. The SDK makes each storage write atomic.
// The career attachment is a separate write, so retain both original byte streams before
// replacing either one. Only a pair that still matches this repair may be resumed.
template <typename CurrentCareer>
bool persist_progressive_recovery(const std::string &career_id, const MarketCopies &current,
                                  const MarketCopy &original, const std::string &candidate,
                                  CurrentCareer still_current)
{
    const auto *saves = career::detail::live_saves();
    if (!saves || !saves->data_set || !storage::available() || current.invalid || current.unreadable ||
        !current.data.ok || current.data.version != 1 || !current.store.ok || !still_current())
        return false;

    auto matches = [&](const MarketCopies &pair, const std::string &store, const std::string &data) {
        return !pair.unreadable && !pair.invalid && pair.store.ok && pair.data.ok &&
               pair.store.text == store && pair.data.text == data && pair.data.version == current.data.version;
    };
    if (!matches(read_market_snapshot(career_id, true), current.store.text, current.data.text))
        return false;

    const std::string path = storage_path(career_id);
    const std::string backup_path = path + ".pc3-original";
    std::string backup_text;
    uint64_t backup_size = 0;
    const auto present = storage::size(backup_path, &backup_size);
    if (present == storage::Result::invalid) {
        if (current.data.payload != original.payload || current.store.payload != original.payload)
            return false;
        const auto backup = json::Value::object({{"career", career_id}, {"data", current.data.text},
                                                {"storage", current.store.text}, {"version", current.data.version}});
        const std::string text = json::dump(backup);
        if (storage::write(backup_path, text) != storage::Result::ok ||
            storage::read(backup_path, backup_text) != storage::Result::ok || backup_text != text)
            return false;
    } else if (present != storage::Result::ok || storage::read(backup_path, backup_text) != storage::Result::ok) {
        return false;
    }

    const auto strict = json::ParseOptions::strict();
    const auto backup = json::parse(backup_text, strict);
    const std::string old_data(backup["data"].as_string());
    const std::string old_store(backup["storage"].as_string());
    if (backup["career"].as_string() != career_id || backup["version"].as_int(-1) != current.data.version ||
        json::parse(old_data, strict) != original.payload || json::parse(old_store, strict) != original.payload)
        return false;

    if ((current.store.text != old_store && current.store.text != candidate) ||
        (current.data.text != old_data && current.data.text != candidate) || !still_current() ||
        !matches(read_market_snapshot(career_id, true), current.store.text, current.data.text))
        return false;

    if (current.store.text != candidate && storage::write(path, candidate) != storage::Result::ok)
        return false;
    if (!matches(read_market_snapshot(career_id, true), candidate, current.data.text) || !still_current())
        return false;
    if (current.data.text != candidate)
        saves->data_set(career_id.c_str(), kAddon, current.data.version, {candidate.data(), candidate.size()});
    // Read back even on an SDK error. It is the contents, not the status code, that
    // determine whether both writes landed or the first copy needs rolling back.
    const auto after = read_market_snapshot(career_id, true);
    if (matches(after, candidate, candidate))
        return still_current();
    if (matches(after, candidate, old_data) && still_current()) {
        if (storage::write(path, old_store) != storage::Result::ok ||
            !matches(read_market_snapshot(career_id, true), old_store, old_data))
            log("[silly-season] PC3: incomplete rollback for %s; original copies retained in %s",
                career_id.c_str(), backup_path.c_str());
    }
    return false;
}
