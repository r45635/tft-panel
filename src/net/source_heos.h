// The hi-fi itself as the source: a HEOS player (Denon, Marantz) says what it plays, whoever
// sends it - Spotify Connect, AirPlay, Bluetooth, a radio, its inputs - so the panel shows it,
// with lyrics from the usual ladder. Where the music server sees only its own zone, the player
// sees everything that comes out of it (docs/ARCHITECTURE.md).
//
// One TCP socket to any player on the network (src/net/heos.h); every player it knows is a zone,
// with one output, its own volume. The player pushes its state, its track and its position as
// events on that socket; the panel reads them in pump() and asks again every few seconds in
// case one was missed. No library, queue or grouping here.
#pragma once

#if defined(SOURCE_HEOS)

#include <WiFiClient.h>

#include "heos.h"
#include "source.h"

namespace net {

class HeosSource : public Source {
  public:
    const char *name() const override { return "heos"; }
    // No lyrics of its own: the ladder (lyrics_ladder.h) supplies them, as in direct mode.
    Capabilities caps() const override { return {false, false, false}; }

    bool ready() const override { return connected_ && !players_.empty(); }
    bool connect(uint32_t now) override;
    // For the automatic choice (source_choice.h), which already knows the players on the network
    // from the hi-fi power scan: opens the socket to this one, no mDNS query of its own. Throttled
    // like connect(). `name` is how the player announces itself, for the status line.
    bool connectTo(const String &ip, const String &name, uint32_t now);
    // Made the source in use while already connected behind another one: publishes what it has.
    void bringForward();
    const String &host() const { return host_; }
    void reset() override;
    void pump() override;

    bool zonesDue(uint32_t now) const override;
    bool refreshZones() override;
    bool nowPlayingDue(uint32_t now) const override;
    void pollNowPlaying() override;
    void zoneSelectionChanged() override { followedDirty_ = true; }
    bool anyZonePlaying() const override;
    // For the automatic choice: what the music server's zones hold, so a player carrying the
    // server's own stream is not taken for another source, and whether the players' own inputs
    // (the TV) count as music (heos::fromServer, heos::isInput). Empty: every player counts.
    void setFilter(std::vector<heos::ServerTrack> serverTracks, bool inputsCount) {
        serverTracks_ = std::move(serverTracks);
        inputsCount_ = inputsCount;
    }
    std::shared_ptr<std::vector<ZoneInfo>> zoneList() const override;
    // The wake-up's radio: plays `url` on the player `pid` (browse/play_stream). Net task; works
    // behind another source too, on the quiet socket. false = refused or no answer (logged).
    bool playUrl(heos::Pid pid, const String &url);
    // The player that announces itself as `name` (hifi_power's device name), as a zone id: "" if none.
    String zoneIdNamed(const String &name) const;
    // That player plays something the panel would follow (not the server's own stream).
    bool zonePlaying(const String &zoneId) const;

    void command(const Command &c) override;
    bool fetchLyrics(const String &zoneId) override;
    String whyNoLyrics() const override;
    bool lyricsMayAppear() const override;

    internal::HttpResult browse(JsonDocument &, JsonDocument &) override { return {501, "", "no library with the hi-fi"}; }
    internal::HttpResult browseLoad(JsonDocument &, JsonDocument &) override { return {501, "", "no library with the hi-fi"}; }
    // The player hands over the cover's own address (its service's CDN): the key is the URL.
    String imageUrl(const String &imageKey, int px) const override;

  private:
    // Everything the panel knows about one player, kept up to date by the events.
    struct PlayerState {
        heos::Player info;
        String state;           // "play" | "pause" | "stop" | "" (not asked yet)
        heos::Media media;
        bool mediaKnown = false;
        uint32_t mediaChangedAt = 0;   // the track changed: its length comes with the first progress
        int volume = -1;        // 0..100, -1 not asked yet
        bool muted = false;
        bool hasProgress = false;
        uint32_t positionMs = 0, durationMs = 0, positionAt = 0;   // positionAt: millis() of the sample
        String staleTitle;          // the title held when a new length arrived (see publishPlayer)
        uint32_t staleSince = 0;
    };

    // One command, its answer. Events read meanwhile are handled. The answer's `payload` is left
    // in `doc`; false on a failed command, a closed socket or no answer in time.
    bool open(const String &ip, const String &announced);
    bool request(const String &line, JsonDocument &doc, heos::Reply &r, uint32_t timeoutMs = 4000);
    bool readLine(String &line, uint32_t timeoutMs);
    void handleEvent(const heos::Reply &r);
    void holdTitle(PlayerState &p);
    void dropConnection(const char *why);
    PlayerState *find(heos::Pid pid);
    bool counts(const PlayerState &p) const;     // playing it would be another source
    bool isServers(const PlayerState &p) const;  // the server's own stream (setFilter)
    PlayerState *followed();
    bool refreshPlayer(PlayerState &p, bool withMedia);
    void publishPlayer(PlayerState &p);
    static OutputInfo outputOf(const PlayerState &p);

    WiFiClient sock_;
    bool connected_ = false;
    String host_;               // the player answering the socket, as announced
    String lineBuf_;
    std::vector<PlayerState> players_;
    bool playersDirty_ = true;   // ask for the list again (first time, players_changed)
    bool followedDirty_ = true;  // publish the followed player at once
    uint32_t lastDiscoveryAt_ = 0, lastZonesAt_ = 0, lastNowPlayingAt_ = 0, lastFollowedAskAt_ = 0;
    uint32_t lastHeartbeatAt_ = 0;
    std::vector<heos::ServerTrack> serverTracks_;
    bool inputsCount_ = true;
};

}  // namespace net

#endif  // SOURCE_HEOS
