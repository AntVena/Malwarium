// wifi_event.h: one Wi-Fi event on a walk, as a run: what the radio's queue turned up, and what the
// pet met there, which B plays out. The game resolves the first, since it owns the queue and the
// ledger. The roll of the second is this event's own rule.
#pragma once

#include <cstdint>

#include "core/net/airwaves.h"   // NetDiscovery
#include "tunables.h"

namespace mal {

// What the pet meets on the event. Sleeping and Open both pay the loot pool, Awakened
// is a wild fight, Friendly is an ally buff for the next few battles.
enum class WifiOutcome { SleepingGuardian, AwakenedGuardian, OpenCache, FriendlyVisit };

struct WifiEvent {
    // The screen draws the pet taking the network in (FX_ABSORB), and how much of the glyph it
    // gets through is the reward the line states in words: a new network is eaten whole, one
    // it is fond of is nibbled, home turf is left standing.
    NetDiscovery discovery = NetDiscovery::None;
    // The sentence the discovery beat wrote, naming the network; "" for an empty queue.
    // Sized so every template fits around a display name capped at 18 characters.
    char discoveryLine[40] = "";
    WifiOutcome outcome = WifiOutcome::SleepingGuardian;

    // `roll` is 0..99. A guardian only wakes for an operator who is broadcasting after
    // a real handshake capture: discovering a network never makes them hot, so an
    // operator who is not sneaks the cache instead of being attacked.
    void rollOutcome(int roll, bool broadcasting) {
        if (roll < kWifiSleepingPct)
            outcome = WifiOutcome::SleepingGuardian;
        else if (roll < kWifiSleepingPct + kWifiAwakenedPct)
            outcome = broadcasting ? WifiOutcome::AwakenedGuardian : WifiOutcome::SleepingGuardian;
        else if (roll < kWifiSleepingPct + kWifiAwakenedPct + kWifiOpenCachePct)
            outcome = WifiOutcome::OpenCache;
        else
            outcome = WifiOutcome::FriendlyVisit;
    }

    // The line under the banner that says what was met.
    const char* outcomeLine() const {
        switch (outcome) {
            case WifiOutcome::SleepingGuardian: return "GUARDIAN'S ASLEEP...";
            case WifiOutcome::AwakenedGuardian: return "GUARDIAN AWAKENS!";
            case WifiOutcome::OpenCache: return "CACHE WIDE OPEN...";
            case WifiOutcome::FriendlyVisit: return "A FRIEND STOPS BY...";
        }
        return "";
    }
};

}  // namespace mal
