#include <swofty/events.hpp>
#include <swofty/systems/career.hpp>

using namespace swofty;

namespace {
void observe(const char *event, const events::Context &ctx, const career::events::SeasonStart *start = nullptr)
{
    const auto &view = ctx.career();
    const std::string slot = career::saves::current();
    std::string payload;
    if (start)
        payload = " reported_year=" + std::to_string(start->year) + " reported_index=" + std::to_string(start->season_index);
    if (!view) {
        log("[ss-year] event=%s slot=%s context=absent%s", event, slot.empty() ? "-" : slot.c_str(), payload.c_str());
        return;
    }
    log("[ss-year] event=%s slot=%s id=%s group=%s context_year=%d context_season=%d round=%d%s",
        event, slot.empty() ? "-" : slot.c_str(), view->id.empty() ? "-" : view->id.c_str(),
        view->data_group.empty() ? "-" : view->data_group.c_str(), view->year, view->season, view->round, payload.c_str());
}
}

SWOFTY_ON_LOAD
{
    log("[ss-year] probe=1.0.0");
    for (const char *event : {"career.created", "career.loaded", "career.hub", "career.saved", "career.unloaded"}) {
        auto result = events::on(event).after([event](std::span<const std::byte>, const events::Context &ctx) {
            observe(event, ctx);
        });
        log("[ss-year] attach=%s result=%s", event, events::name(result));
    }
    auto result = events::on<career::events::SeasonStart>().after(
        [](const career::events::SeasonStart &start, const events::Context &ctx) {
            observe("career.season.start", ctx, &start);
        });
    log("[ss-year] attach=career.season.start result=%s", events::name(result));
}

SWOFTY_ADDON()
