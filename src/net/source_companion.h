// The TextFromTrack companion over its LAN HTTP API: the panel's original and recommended
// source. Discovery by mDNS or a fixed address, polling, and the only path to lyrics.
#pragma once

#include "source.h"

namespace net {

class CompanionSource : public Source {
  public:
    const char *name() const override { return "companion"; }
    Capabilities caps() const override { return {true, true, board::HAS_QUEUE || BOARD_HAS_GROUPING}; }

    bool ready() const override { return baseUrl_.length() > 0; }
    const String &url() const { return baseUrl_; }
    bool connect(uint32_t now) override;
    void reset() override;

    bool zonesDue(uint32_t now) const override;
    bool refreshZones() override;
    bool nowPlayingDue(uint32_t now) const override;
    void pollNowPlaying() override;
    void zoneSelectionChanged() override { lastZonesAt_ = 0; }
    bool anyZonePlaying() const override { return anyPlaying_; }
    std::shared_ptr<std::vector<ZoneInfo>> zoneList() const override { return lastList_; }

    void command(const Command &c) override;
    bool fetchLyrics(const String &zoneId) override;

    internal::HttpResult browse(JsonDocument &body, JsonDocument &resp) override;
    internal::HttpResult browseLoad(JsonDocument &body, JsonDocument &resp) override;
    internal::HttpResult queue(const String &zoneId, QueueItems &out) override;
    internal::HttpResult playFromHere(const String &zoneId, uint32_t queueItemId) override;
#if BOARD_HAS_GROUPING
    internal::HttpResult groupOutputs(const std::vector<String> &outputIds, bool group) override;
    internal::HttpResult transferZone(const String &fromId, const String &toId) override;
#endif
    String imageUrl(const String &imageKey, int px) const override;

  private:
    internal::HttpResult request(const String &path, const JsonDocument *body, JsonDocument &doc,
                                 uint32_t timeoutMs);
    internal::HttpResult getJson(const String &path, JsonDocument &doc, uint32_t timeoutMs) {
        return request(path, nullptr, doc, timeoutMs);
    }
    void reportFailure(const char *what, const internal::HttpResult &r);

    String baseUrl_;            // "http://host:port", empty until discovered
    bool fromMdns_ = false;     // a discovered address is dropped after repeated failures
    int consecutiveFails_ = 0;
    bool anyPlaying_ = false;   // from the last zone list
    std::shared_ptr<std::vector<ZoneInfo>> lastList_;
    uint32_t lastDiscoveryAt_ = 0, lastZonesAt_ = 0, lastNowPlayingAt_ = 0;
    // Each zone's outputs from the last zone list: what an idle zone's volume acts on (its
    // now-playing answers 404 and says nothing).
    struct ZoneOutputs {
        String zoneId;
        std::vector<OutputInfo> outputs;
    };
    std::vector<ZoneOutputs> zoneOutputs_;
};

}  // namespace net
