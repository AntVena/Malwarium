// net_status.h: how a join of the home network is going, pushed by the platform tier
// (platform/esp32/net_sta.h) to Game::setNetStatus. A host build never pushes one, so it stays
// Idle.
//
// The OUTCOME only, and never the credentials, so nothing that draws or stores it can leak a
// passphrase.
#pragma once

namespace mal {

enum class NetState : unsigned char {
    Idle,        // no attempt in flight
    Connecting,  // associating / waiting on DHCP
    Online,      // associated, address acquired
    Failed,      // the attempt gave up (wrong passphrase, out of range, no DHCP)
};

struct NetStatus {
    NetState state = NetState::Idle;
    char ip[16] = {0};   // dotted quad once Online, empty otherwise
};

} // namespace mal
