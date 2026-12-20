#include "FileHasher.h"

#include <fstream>
#include <sstream>
#include <iomanip>
#include <stdexcept>
#include <stdint.h>

using namespace std;

namespace
{
    uint32_t rotateRight(uint32_t value, uint32_t bits)
    {
        return (value >> bits) | (value << (32 - bits));
    }

    uint32_t choose(uint32_t e, uint32_t f, uint32_t g)
    {
        return (e & f) ^ (~e & g);
    }

    uint32_t majority(uint32_t a, uint32_t b, uint32_t c)
    {
        return (a & b) ^ (a & c) ^ (b & c);
    }

    uint32_t bigSigma0(uint32_t x)
    {
        return rotateRight(x, 2) ^
               rotateRight(x, 13) ^
               rotateRight(x, 22);
    }

    uint32_t bigSigma1(uint32_t x)
    {
        return rotateRight(x, 6) ^
               rotateRight(x, 11) ^
               rotateRight(x, 25);
    }

    uint32_t smallSigma0(uint32_t x)
    {
        return rotateRight(x, 7) ^
               rotateRight(x, 18) ^
               (x >> 3);
    }

    uint32_t smallSigma1(uint32_t x)
    {
        return rotateRight(x, 17) ^
               rotateRight(x, 19) ^
               (x >> 10);
    }

    const uint32_t K[64] =
    {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5,
        0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
        0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
        0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7,
        0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
        0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
        0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5,
        0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
        0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
    };

    void processBlock(
        const unsigned char* block,
        uint32_t state[8])
    {
        uint32_t w[64];

        for (int i = 0; i < 16; ++i)
        {
            int index = i * 4;

            w[i] =
                (static_cast<uint32_t>(block[index]) << 24) |
                (static_cast<uint32_t>(block[index + 1]) << 16) |
                (static_cast<uint32_t>(block[index + 2]) << 8) |
                static_cast<uint32_t>(block[index + 3]);
        }

        for (int i = 16; i < 64; ++i)
        {
            w[i] =
                smallSigma1(w[i - 2]) +
                w[i - 7] +
                smallSigma0(w[i - 15]) +
                w[i - 16];
        }

        uint32_t a = state[0];
        uint32_t b = state[1];
        uint32_t c = state[2];
        uint32_t d = state[3];
        uint32_t e = state[4];
        uint32_t f = state[5];
        uint32_t g = state[6];
        uint32_t h = state[7];

        for (int i = 0; i < 64; ++i)
        {
            uint32_t temp1 =
                h +
                bigSigma1(e) +
                choose(e, f, g) +
                K[i] +
                w[i];

            uint32_t temp2 =
                bigSigma0(a) +
                majority(a, b, c);

            h = g;
            g = f;
            f = e;
            e = d + temp1;
            d = c;
            c = b;
            b = a;
            a = temp1 + temp2;
        }

        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
        state[4] += e;
        state[5] += f;
        state[6] += g;
        state[7] += h;
    }
}

string FileHasher::SHA256(const string& filePath)
{
    ifstream file;

    file.open(filePath, ios::binary);

    if (!file)
    {
        throw runtime_error("Could not open file: " + filePath);
    }

    uint32_t state[8] =
    {
        0x6a09e667,
        0xbb67ae85,
        0x3c6ef372,
        0xa54ff53a,
        0x510e527f,
        0x9b05688c,
        0x1f83d9ab,
        0x5be0cd19
    };

    unsigned char buffer[64];

    uint64_t totalBytes = 0;

    while (file.read(
        reinterpret_cast<char*>(buffer),
        sizeof(buffer)))
    {
        processBlock(buffer, state);
        totalBytes += 64;
    }

    streamsize remaining = file.gcount();

    if (remaining > 0)
    {
        totalBytes += static_cast<uint64_t>(remaining);
    }

    // Padding
    unsigned char finalBlock[128] = { 0 };

    if (remaining > 0)
    {
        for (int i = 0; i < remaining; ++i)
        {
            finalBlock[i] = buffer[i];
        }
    }

    finalBlock[remaining] = 0x80;

    uint64_t bitLength = totalBytes * 8;

    int paddingSize =
        (remaining < 56) ? 64 : 128;

    for (int i = 0; i < 8; ++i)
    {
        finalBlock[paddingSize - 1 - i] =
            static_cast<unsigned char>(
                bitLength >> (i * 8));
    }

    processBlock(finalBlock, state);

    if (paddingSize == 128)
    {
        processBlock(finalBlock + 64, state);
    }

    ostringstream result;

    for (int i = 0; i < 8; ++i)
    {
        result
            << hex
            << setw(8)
            << setfill('0')
            << state[i];
    }

    return result.str();
}