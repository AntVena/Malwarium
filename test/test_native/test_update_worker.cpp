// test_update_worker.cpp: native gates for the order an update runs in (app/update_worker.h),
// against a stand-in for the network, the hash, the flash slot and the card. What they hold
// is that nothing goes live unproven and nothing is left open, whatever stops the job.
//
// One slice of the native suite; see test_gates.h for the shared fixtures and test_main.cpp
// for the roster that runs these.
#include "test_gates.h"
#include "core/app/update_worker.h"

namespace {

constexpr uint32_t kOnlineWait = 20000;
constexpr uint32_t kStall = 10000;
constexpr uint32_t kSize = 10000;   // two whole chunks of the worker's and a part

constexpr uint32_t kListedCode = 90909;   // the version of both rows the host lists

// The device. `trace` is every step it was asked to take, one letter each: L list, O open the
// staging, D open the download, # start the hash, w write, X close the download, H finish the
// hash, C commit, ~ discard, and a report as its state's own letter (d v i ! or .).
class FakeDevice : public IUpdateIo {
public:
    explicit FakeDevice(UpdateJob& job) : job_(job) {
        for (uint32_t i = 0; i < kSize; ++i) body.push_back(static_cast<uint8_t>(i * 7 + i / 256));
    }

    std::vector<uint8_t> body;      // what the host has to send
    size_t arrived = kSize;         // how much of it is here to be read
    bool host = true;               // still connected
    UpdateFail list = UpdateFail::None;
    bool listed = true, badList = false;
    InstallFail staging = InstallFail::None, download = InstallFail::None;
    bool writes = true, commits = true;
    uint32_t fw = 1, web = 1;

    std::string trace;
    std::vector<uint8_t> kept;      // what was written to the staging
    std::string url, committed;
    uint32_t stagedSize = 0;
    UpdateTarget stagedFor = UpdateTarget::None;
    UpdateStatus found;
    InstallStatus last;
    int progress = 0;

    UpdateFail fetchList(char* out, size_t cap, size_t* len) override {
        trace += 'L';
        if (list != UpdateFail::None) return list;
        std::string digest;
        char hex[3];
        for (int i = 0; i < 32; ++i) {
            std::snprintf(hex, sizeof(hex), "%02x", digestOf(body)[i]);
            digest += hex;
        }
        const auto row = [&](const char* id, const char* url) {
            return std::string("{\"id\":\"") + id +
                   "\",\"version\":\"9.9.9\",\"code\":" + std::to_string(kListedCode) +
                   ",\"url\":\"" + url + "\",\"size\":" + std::to_string(kSize) +
                   ",\"sha256\":\"" + digest + "\"}";
        };
        std::string text = "{\"artifacts\":[";
        if (listed) text += row("firmware", "http://h/fw") + "," + row("web", "http://h/web");
        text += badList ? "]" : "]}";
        CHECK(text.size() <= cap);
        std::memcpy(out, text.data(), text.size());
        *len = text.size();
        return UpdateFail::None;
    }
    uint32_t firmwareCode() override { return fw; }
    uint32_t webCode() override { return web; }

    InstallFail openDownload(const char* u) override { trace += 'D'; url = u; return download; }
    size_t waiting() override { return arrived - read_; }
    size_t read(uint8_t* to, size_t n) override {
        CHECK(n <= arrived - read_);
        std::memcpy(to, sent().data() + read_, n);
        read_ += n;
        return n;
    }
    bool connected() override { return host; }
    void closeDownload() override { trace += 'X'; }

    InstallFail openStaging(UpdateTarget t, uint32_t size) override {
        trace += 'O';
        stagedFor = t;
        stagedSize = size;
        kept.clear();
        read_ = 0;
        return staging;
    }
    bool write(const uint8_t* p, size_t n) override {
        trace += 'w';
        kept.insert(kept.end(), p, p + n);
        return writes;
    }
    bool commit(const UpdateArtifact& a) override {
        trace += 'C';
        committed = a.id;
        return commits;
    }
    void discard() override { trace += '~'; }

    void hashStart() override { trace += '#'; hashed_.clear(); }
    void hashAdd(const uint8_t* p, size_t n) override { hashed_.insert(hashed_.end(), p, p + n); }
    void hashFinish(uint8_t out[32]) override {
        trace += 'H';
        std::memcpy(out, digestOf(hashed_).data(), 32);
    }

    void report(const UpdateStatus& s) override { found = s; job_.report(s); }
    void report(const InstallStatus& s) override {
        if (s.state == InstallState::Downloading) ++progress;
        trace += s.state == InstallState::Downloading ? 'd'
               : s.state == InstallState::Verifying   ? 'v'
               : s.state == InstallState::Installing  ? 'i'
               : s.state == InstallState::Done        ? '.' : '!';
        CHECK(s.restartNeeded ==
              (s.state == InstallState::Done && s.target == UpdateTarget::Firmware));
        last = s;
        job_.report(s);
    }

    // A damaged copy of the body on the wire; the list still names the good one's digest.
    int damagedAt = -1;

private:
    std::vector<uint8_t> sent() const {
        std::vector<uint8_t> b = body;
        if (damagedAt >= 0) b[static_cast<size_t>(damagedAt)] ^= 1;
        b.resize(b.size() + 64, 0xEE);   // a host that goes on past what it declared
        return b;
    }
    // Any change of a byte changes it, which is all that is asked of it here.
    static std::vector<uint8_t> digestOf(const std::vector<uint8_t>& b) {
        std::vector<uint8_t> d(32, 0);
        for (size_t i = 0; i < b.size(); ++i)
            d[i % 32] = static_cast<uint8_t>(d[i % 32] * 31 + b[i] + 1);
        return d;
    }

    UpdateJob& job_;
    std::vector<uint8_t> hashed_;
    size_t read_ = 0;
};

struct Bench {
    UpdateJob job;
    FakeDevice dev{job};
    UpdateWorker worker{dev, kOnlineWait, kStall};
    uint32_t now = 5000000;

    void net(NetState s) { NetStatus n; n.state = s; job.reportNet(n); }
    void step(uint32_t ms = 10) { now += ms; worker.service(job, now); }
    // A check that finds both, then the yes to one of them, with the network up.
    void start(UpdateTarget t) {
        CHECK(job.startCheck());
        net(NetState::Online);
        step();
        CHECK(!job.live() && job.startInstall(t));
        net(NetState::Online);
        dev.trace.clear();
    }
    void run() { for (int i = 0; i < 50 && job.live(); ++i) step(); CHECK(!job.live()); }
};

}  // namespace

// --- Gate: a check is one fetch, and says what is newer or which step gave up ---
void test_update_check_ends_in_one_answer() {
    for (const auto& [fw, web, state] :
         {std::tuple{1u, 90909u, UpdateState::Available}, {90909u, 1u, UpdateState::Available},
          {90909u, 90909u, UpdateState::UpToDate}}) {
        Bench b;
        b.dev.fw = fw;
        b.dev.web = web;
        CHECK(b.job.startCheck());
        b.step();
        CHECK(b.dev.trace.empty());                 // nothing is asked of a network not up yet
        b.net(NetState::Online);
        b.step();
        CHECK(!b.job.live() && b.dev.trace == "L" && b.dev.found.state == state);
        CHECK(b.dev.found.offers(UpdateTarget::Firmware) == (fw == 1));
        CHECK(b.dev.found.offers(UpdateTarget::Web) == (web == 1));
    }
    const auto failsWith = [](auto prepare) {
        Bench b;
        prepare(b.dev);
        CHECK(b.job.startCheck());
        b.net(NetState::Online);
        b.step();
        CHECK(!b.job.live() && b.dev.found.state == UpdateState::Failed);
        return b.dev.found.fail;
    };
    CHECK(failsWith([](FakeDevice& d) { d.list = UpdateFail::NoAnswer; }) == UpdateFail::NoAnswer);
    CHECK(failsWith([](FakeDevice& d) { d.badList = true; }) == UpdateFail::Malformed);

    // A network that never comes up ends the check too, and gives the radio back.
    Bench b;
    CHECK(b.job.startCheck());
    b.step();
    b.step(kOnlineWait);
    CHECK(!b.job.live() && b.dev.trace.empty());
    CHECK(b.dev.found.state == UpdateState::Failed && b.dev.found.fail == UpdateFail::NoNetwork);
}

// --- Gate: every byte is staged and proven before any of it goes live ---
void test_update_install_goes_live_only_once_proven() {
    for (const UpdateTarget t : {UpdateTarget::Firmware, UpdateTarget::Web}) {
        const bool firmware = t == UpdateTarget::Firmware;
        Bench b;
        b.dev.arrived = kSize + 64;                  // a host that sends more than it declared
        b.start(t);
        b.run();
        CHECK(b.dev.trace == "LOD#dwwwXvHiC.");
        CHECK(b.dev.kept == b.dev.body && b.dev.stagedSize == kSize && b.dev.stagedFor == t);
        CHECK(b.dev.url == (firmware ? "http://h/fw" : "http://h/web"));
        CHECK(b.dev.committed == (firmware ? "firmware" : "web"));
        CHECK(b.dev.last.target == t && b.dev.last.received == kSize && b.dev.last.total == kSize);
        // Only the firmware needs a restart to take effect.
        CHECK(b.dev.last.restartNeeded == firmware && b.worker.restartPending() == firmware);
        b.step();
        CHECK(b.dev.trace == "LOD#dwwwXvHiC.");      // finished is finished
    }
}

// --- Gate: a download that isn't what was published is thrown away ---
void test_update_install_throws_away_a_bad_download() {
    Bench damaged;
    damaged.dev.damagedAt = kSize - 1;
    damaged.start(UpdateTarget::Firmware);
    damaged.run();
    CHECK(damaged.dev.trace == "LOD#dwwwXvH~!");
    CHECK(damaged.dev.last.fail == InstallFail::Corrupt && !damaged.worker.restartPending());

    // The host hangs up part way, or says nothing more: the bytes already here are read first.
    Bench cut;
    cut.dev.arrived = 5000;
    cut.start(UpdateTarget::Web);
    cut.dev.host = false;
    cut.run();
    CHECK(cut.dev.trace == "LOD#dwwX~!" && cut.dev.last.fail == InstallFail::Truncated);
    CHECK(cut.dev.last.received == 5000);

    for (const size_t sent : {0, 100}) {
        Bench silent;
        silent.dev.arrived = sent;
        silent.start(UpdateTarget::Web);
        silent.step();
        if (sent > 0) silent.step();
        silent.step(kStall - 1);
        CHECK(silent.job.live());
        silent.step(1);
        CHECK(!silent.job.live() && silent.dev.last.fail == InstallFail::Truncated);
    }
}

// --- Gate: whichever step fails says so, and closes what was open and nothing else ---
void test_update_install_failure_leaves_nothing_open() {
    struct Case {
        void (*prepare)(FakeDevice&);
        const char* trace;
        InstallFail says;
    };
    static const Case cases[] = {
        {[](FakeDevice& d) { d.list = UpdateFail::NoAnswer; }, "L!", InstallFail::NoNetwork},
        {[](FakeDevice& d) { d.list = UpdateFail::NoManifest; }, "L!", InstallFail::NotOffered},
        {[](FakeDevice& d) { d.listed = false; }, "L!", InstallFail::NotOffered},
        // Still listed, but what is installed is no older.
        {[](FakeDevice& d) { d.fw = kListedCode; }, "L!", InstallFail::NotOffered},
        {[](FakeDevice& d) { d.staging = InstallFail::NoRoom; }, "LO!", InstallFail::NoRoom},
        {[](FakeDevice& d) { d.download = InstallFail::NotOffered; }, "LODX~!",
         InstallFail::NotOffered},
        {[](FakeDevice& d) { d.writes = false; }, "LOD#dwX~!", InstallFail::WriteFailed},
        {[](FakeDevice& d) { d.commits = false; }, "LOD#dwwwXvHiC!", InstallFail::WriteFailed},
    };
    for (const Case& c : cases) {
        Bench b;
        b.start(UpdateTarget::Firmware);
        c.prepare(b.dev);
        b.run();
        CHECK(b.dev.trace == c.trace && b.dev.last.fail == c.says);
        CHECK(b.dev.last.target == UpdateTarget::Firmware && !b.worker.restartPending());
        // One that gets no further than the list has nothing to say about the last one's size.
        b.dev.listed = false;
        CHECK(b.job.startInstall(UpdateTarget::Firmware));
        b.net(NetState::Online);
        b.run();
        CHECK(b.dev.last.received == 0 && b.dev.last.total == 0);
        // The next try starts clean, and works.
        b.dev.list = UpdateFail::None;
        b.dev.listed = b.dev.writes = b.dev.commits = true;
        b.dev.staging = b.dev.download = InstallFail::None;
        b.dev.fw = 1;
        CHECK(b.job.startInstall(UpdateTarget::Firmware));
        b.net(NetState::Online);
        b.dev.trace.clear();
        b.run();
        CHECK(b.dev.trace == "LOD#dwwwXvHiC." && b.worker.restartPending());
    }
}

// --- Gate: a job that is called off, or loses its network, is cleaned up once ---
void test_update_install_called_off_is_cleaned_up() {
    Bench off;
    off.start(UpdateTarget::Web);
    off.step();
    off.step();
    off.net(NetState::Failed);                       // ends the job from the engine's side
    CHECK(!off.job.live());
    off.step();
    off.step();
    CHECK(off.dev.trace == "LOD#dwX~");

    // A network that drops without a word is waited for, then given up on.
    Bench lost;
    lost.start(UpdateTarget::Web);
    lost.step();
    lost.step();
    lost.net(NetState::Connecting);
    lost.step();
    lost.step(kOnlineWait - 1);
    CHECK(lost.job.live() && lost.dev.trace == "LOD#dw");
    lost.step(1);
    CHECK(!lost.job.live() && lost.dev.trace == "LOD#dwX~!");
    CHECK(lost.dev.last.fail == InstallFail::NoNetwork);

    // One that never came up at all says which install it was, and the next waits as long.
    Bench never;
    never.start(UpdateTarget::Web);
    never.net(NetState::Connecting);
    for (int tries = 0; tries < 2; ++tries) {
        never.step();
        never.step(kOnlineWait - 1);
        CHECK(never.job.live());
        never.step(1);
        CHECK(!never.job.live() && never.dev.last.target == UpdateTarget::Web);
        CHECK(never.dev.trace == std::string(tries + 1, '!'));
        never.step();
        CHECK(never.job.startInstall(UpdateTarget::Web));
    }

    // Called off and the other one asked for between two steps: the first is closed first.
    Bench other;
    other.start(UpdateTarget::Web);
    other.step();
    other.net(NetState::Failed);
    CHECK(other.job.startInstall(UpdateTarget::Firmware));
    other.net(NetState::Online);
    other.run();
    CHECK(other.dev.trace == "LOD#dX~LOD#dwwwXvHiC.");

    // One that comes back carries on where it was, and the wait starts afresh next time.
    Bench back;
    back.start(UpdateTarget::Web);
    back.step();
    back.net(NetState::Connecting);
    back.step();
    back.net(NetState::Online);
    back.step(kStall - 100);
    back.net(NetState::Connecting);
    back.step();
    back.step(kOnlineWait - 1);
    CHECK(back.job.live());
    back.net(NetState::Online);
    back.run();
    CHECK(back.dev.last.state == InstallState::Done && back.dev.kept == back.dev.body);

    Bench check;
    CHECK(check.job.startCheck());
    check.step();
    check.step(kOnlineWait);
    CHECK(!check.job.live() && check.dev.found.fail == UpdateFail::NoNetwork);
    CHECK(check.dev.trace.empty());
}

// --- Gate: progress is told often enough to move a bar and no oftener ---
void test_update_install_paces_its_progress() {
    Bench b;
    b.dev.arrived = 0;
    b.start(UpdateTarget::Web);
    b.step();
    CHECK(b.dev.progress == 1 && b.dev.last.received == 0 && b.dev.last.total == kSize);
    for (int i = 0; i < 100; ++i) { b.dev.arrived += 10; b.step(); }
    CHECK(b.dev.progress == 6);                      // a second's worth, five a second
    CHECK(b.dev.last.received == 1000);
}
