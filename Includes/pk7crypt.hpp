// pk7crypt.hpp — minimal Gen 6/7 (PK6/PK7) decryption for reading block A.
// Pure C++, no CTRPluginFramework dependency, so the same file builds on PC for testing.
//
// Format (verify against PKHeX before trusting on hardware):
//   0x00 u32  encryption constant (EC), unencrypted
//   0x06 u16  checksum (sum of decrypted u16 words 0x08..0xE7), unencrypted
//   0x08..0xE7 four 0x38-byte blocks, shuffled then XOR-encrypted
//   Block A (decrypted): 0x08 species, 0x0C TID, 0x0E SID, 0x18 PID
#pragma once
#include <cstdint>
#include <cstring>

namespace pk7 {

constexpr uint32_t kStoredSize = 0xE8;  // box size; party adds 0x1C of battle stats we don't need
constexpr uint32_t kBlockSize  = 0x38;
constexpr uint32_t kDataStart  = 0x08;

// The 24 block orders are the permutations of ABCD in lexicographic order.
// kPosOfA[sv] = stored position of block A for shift value sv.
static const uint8_t kPosOfA[24] = {
    0,0,0,0,0,0,   // ABCD ABDC ACBD ACDB ADBC ADCB
    1,1,2,3,2,3,   // BACD BADC BCAD BCDA BDAC BDCA
    1,1,2,3,2,3,   // CABD CADB CBAD CBDA CDAB CDBA
    1,1,2,3,2,3    // DABC DACB DBAC DBCA DCAB DCBA
};

// kPosOfB[sv] = stored position of block B.
static const uint8_t kPosOfB[24] = {
    1,1,2,3,2,3,
    0,0,0,0,0,0,
    2,3,1,1,3,2,
    2,3,1,1,3,2
};

inline uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
inline uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
inline void     wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

// XOR stream over 0x08..0xE7, seeded with the EC. Same operation encrypts and decrypts.
inline void Crypt(uint8_t *data)
{
    uint32_t seed = rd32(data);
    for (uint32_t i = kDataStart; i < kStoredSize; i += 2)
    {
        seed = seed * 0x41C64E6Du + 0x6073u;
        wr16(data + i, rd16(data + i) ^ (uint16_t)(seed >> 16));
    }
}

struct BlockA
{
    uint16_t species;
    uint16_t tid;
    uint16_t sid;
    uint32_t pid;
    bool     isEgg = false;   // block B, IV word (0x74) bit 30
};

// Decrypts a copy of `enc` (at least 0xE8 bytes) and fills `out`.
// Returns false if the checksum doesn't match, i.e. the bytes aren't a valid Pokémon.
inline bool ReadBlockA(const uint8_t *enc, BlockA &out)
{
    uint8_t buf[kStoredSize];
    std::memcpy(buf, enc, kStoredSize);
    Crypt(buf);

    uint16_t sum = 0;
    for (uint32_t i = kDataStart; i < kStoredSize; i += 2) sum += rd16(buf + i);
    if (sum != rd16(buf + 0x06)) return false;

    uint32_t sv = ((rd32(buf) >> 13) & 31) % 24;
    const uint8_t *a = buf + kDataStart + kPosOfA[sv] * kBlockSize;  // block A, wherever it was stored

    out.species = rd16(a + 0x00);   // 0x08 - 0x08
    out.tid     = rd16(a + 0x04);   // 0x0C - 0x08
    out.sid     = rd16(a + 0x06);   // 0x0E - 0x08
    out.pid     = rd32(a + 0x10);   // 0x18 - 0x08
    const uint8_t *b = buf + kDataStart + kPosOfB[sv] * kBlockSize;
    out.isEgg   = (rd32(b + 0x34) >> 30) & 1;   // 0x74 - 0x40
    return true;
}

// ---- Fast species peek, for scanning memory ----
// The XOR stream for word k (from 0x08) uses LCG state x[k+1], and x[k] = A[k]*EC + C[k].
// Precomputing A and C lets the scanner decrypt just block A's species word in O(1).
struct JumpTable
{
    uint32_t a[120];
    uint32_t c[120];
    JumpTable()
    {
        a[0] = 1; c[0] = 0;
        for (int k = 1; k < 120; k++) { a[k] = a[k - 1] * 0x41C64E6Du; c[k] = c[k - 1] * 0x41C64E6Du + 0x6073u; }
    }
};
inline const JumpTable &Jump() { static const JumpTable j; return j; }

// Where block A's species word is stored for a given EC (0x08, 0x40, 0x78 or 0xB0;
// always 4-byte aligned, so it can be fetched with one 32-bit read).
inline uint32_t SpeciesOffset(uint32_t ec) { return kDataStart + kPosOfA[((ec >> 13) & 31) % 24] * kBlockSize; }

// Decrypts just the species word, given the EC and the encrypted word at SpeciesOffset(ec).
inline uint16_t PeekSpeciesWord(uint32_t ec, uint16_t enc)
{
    uint32_t k = (SpeciesOffset(ec) - kDataStart) / 2 + 1;   // LCG state used for that word
    const JumpTable &j = Jump();
    uint32_t x = j.a[k] * ec + j.c[k];
    return (uint16_t)(enc ^ (uint16_t)(x >> 16));
}

// Species a block would have IF it were a valid encrypted Pokémon. Cheap filter only:
// confirm a hit with ReadBlockA, which checks the checksum.
inline uint16_t PeekSpecies(const uint8_t *data)
{
    uint32_t ec = rd32(data);
    return PeekSpeciesWord(ec, rd16(data + SpeciesOffset(ec)));
}

inline uint16_t Tsv(uint16_t tid, uint16_t sid) { return (uint16_t)((tid ^ sid) >> 4); }
inline uint16_t Psv(uint32_t pid)               { return (uint16_t)(((pid >> 16) ^ (pid & 0xFFFF)) >> 4); }

} // namespace pk7
