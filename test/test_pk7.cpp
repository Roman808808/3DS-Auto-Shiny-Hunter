// test_pk7.cpp — PC check for pk7crypt.hpp.
// Build:  g++ -std=c++17 -O2 -I../Includes test_pk7.cpp -o test_pk7
// Usage:  ./test_pk7 pikachu.ek7      (encrypted file exported from PKHeX)
//         ./test_pk7 --selftest        (round-trip test with synthetic data)
#include "pk7crypt.hpp"
#include <cstdio>
#include <cstring>
#include <random>

using namespace pk7;

// Encrypt = shuffle blocks into stored order, then XOR. Test-only.
static const char *kOrders[24] = {
    "ABCD","ABDC","ACBD","ACDB","ADBC","ADCB","BACD","BADC","BCAD","BCDA","BDAC","BDCA",
    "CABD","CADB","CBAD","CBDA","CDAB","CDBA","DABC","DACB","DBAC","DBCA","DCAB","DCBA"};

static void Encrypt(uint8_t *data)
{
    uint16_t sum = 0;
    for (uint32_t i = kDataStart; i < kStoredSize; i += 2) sum += rd16(data + i);
    wr16(data + 0x06, sum);

    uint8_t tmp[kStoredSize];
    std::memcpy(tmp, data, kStoredSize);
    uint32_t sv = ((rd32(data) >> 13) & 31) % 24;
    for (int pos = 0; pos < 4; pos++)
    {
        int block = kOrders[sv][pos] - 'A';
        std::memcpy(data + kDataStart + pos * kBlockSize, tmp + kDataStart + block * kBlockSize, kBlockSize);
    }
    Crypt(data);
}

static int SelfTest(void)
{
    std::mt19937 rng(1234);
    int fails = 0;
    for (int t = 0; t < 10000; t++)
    {
        uint8_t d[kStoredSize];
        for (auto &b : d) b = (uint8_t)rng();
        BlockA want = { (uint16_t)rng(), (uint16_t)rng(), (uint16_t)rng(), (uint32_t)rng() };
        wr16(d + 0x08, want.species); wr16(d + 0x0C, want.tid); wr16(d + 0x0E, want.sid);
        d[0x18] = (uint8_t)want.pid; d[0x19] = (uint8_t)(want.pid >> 8);
        d[0x1A] = (uint8_t)(want.pid >> 16); d[0x1B] = (uint8_t)(want.pid >> 24);
        bool egg = rng() & 1;                  // IV word at 0x74, bit 30 = egg
        d[0x77] = (uint8_t)((d[0x77] & ~0x40) | (egg ? 0x40 : 0));
        Encrypt(d);

        if (PeekSpecies(d) != want.species) fails++;   // fast peek must agree with full decrypt

        BlockA got;
        bool ok = ReadBlockA(d, got);
        if (!ok || got.species != want.species || got.tid != want.tid || got.sid != want.sid || got.pid != want.pid || got.isEgg != egg) fails++;

        d[0x50] ^= 0x01;                       // corrupt one byte: checksum must reject it
        if (ReadBlockA(d, got)) fails++;
    }
    std::printf("selftest: %s (%d failures in 10000 runs)\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s file.ek7 | --selftest\n", argv[0]); return 2; }
    if (!std::strcmp(argv[1], "--selftest")) return SelfTest();

    FILE *f = std::fopen(argv[1], "rb");
    if (!f) { std::perror("open"); return 2; }
    uint8_t d[0x104] = {0};
    size_t n = std::fread(d, 1, sizeof(d), f);
    std::fclose(f);
    if (n < kStoredSize) { std::printf("file too small (%zu bytes)\n", n); return 2; }

    BlockA a;
    if (!ReadBlockA(d, a)) { std::printf("checksum mismatch: not an encrypted ek7, or format assumption wrong\n"); return 1; }
    std::printf("species %u  TID %u  SID %u  PID %08X\n", a.species, a.tid, a.sid, a.pid);
    std::printf("TSV %u  PSV %u  shiny: %s%s\n", Tsv(a.tid, a.sid), Psv(a.pid),
                Tsv(a.tid, a.sid) == Psv(a.pid) ? "yes" : "no", a.isEgg ? "  (egg: PSV is its ESV)" : "");
    return 0;
}
