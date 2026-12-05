#include "../service/svc.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

// Encode on every tick: libldac commits quality transitions while encoding.
// A queue-only test would miss broken rate changes and packetization.
static void TestAdaptiveProfile(uint32_t rate, const DeviceSettings &settings)
{
    LinkInfo link;
    link.codec = "LDAC";
    link.sampleRate = rate;
    link.mtu = 679;
    auto encoder = MakeLdacEncoder();
    std::string error;
    if (!encoder->Init(link, settings, error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        ++failures;
        return;
    }
    const int ceiling = rate == 44100 ? 909 : 990;
    CHECK(encoder->NominalKbps() == ceiling);
    CHECK(encoder->Quality() == "HQ");
    std::vector<float> pcm(rate / 50 * 2);
    for (size_t frame = 0; frame < pcm.size() / 2; ++frame)
        pcm[frame * 2] = pcm[frame * 2 + 1] =
            0.1f * static_cast<float>(std::sin(6.283185307179586 * 1000 * frame / rate));
    size_t packetCount = 0;
    auto tick = [&](unsigned depth) {
        std::vector<std::vector<uint8_t>> packets;
        encoder->Encode(pcm.data(), pcm.size() / 2, packets);
        for (const auto &packet : packets) {
            CHECK(packet.size() > 13 && packet.size() <= 679);
            CHECK(packet[0] == 0x80 && packet[13] == 0xAA);
            CHECK((packet[12] & 0x0f) != 0);
            ++packetCount;
        }
        encoder->Tick(depth);
        CHECK(encoder->NominalKbps() <= ceiling);
    };
    for (int i = 0; i < 100; ++i) tick(0);
    CHECK(encoder->NominalKbps() == ceiling);
    for (int i = 0; i < 100; ++i) tick(30);
    const int congested = encoder->NominalKbps();
    CHECK(congested < ceiling);
    // A persistently backed-up link must not spuriously return to HQ.
    for (int i = 0; i < 100; ++i) tick(12);
    CHECK(encoder->NominalKbps() < ceiling);
    // 90 simulated seconds allow ABR's deliberately slow upward probing.
    for (int i = 0; i < 4500; ++i) tick(0);
    CHECK(encoder->NominalKbps() == ceiling);
    CHECK(packetCount > 1000);
    std::printf("XM5 %u Hz: HQ %d -> congested %d -> recovered %d kbps; %zu valid packets\n",
                rate, ceiling, congested, encoder->NominalKbps(), packetCount);
}

int main()
{
    std::ifstream file(XM5_PROFILE);
    CHECK(file.good());
    std::stringstream contents;
    contents << file.rdbuf();
    DeviceSettings settings;
    std::string note;
    CHECK(ParseSettings(contents.str(), "00:11:22:33:44:55", settings, note));
    CHECK(settings.ldac && settings.adaptive && settings.eqmid == 0);
    CHECK(settings.bits24 && settings.cmMask == LDAC_CM_STEREO);
    CHECK(ToPrefs(settings).ldac_pref_rate == 96000);
    TestAdaptiveProfile(96000, settings);
    TestAdaptiveProfile(48000, settings);
    TestAdaptiveProfile(44100, settings);
    std::printf("XM5 profile/ABR: %d failures\n", failures);
    return failures ? 1 : 0;
}
