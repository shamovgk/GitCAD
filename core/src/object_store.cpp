#include "gitcad/object_store.hpp"

#include <fstream>
#include <sstream>
#include <iomanip>
#include <stdexcept>
#include <array>

// Minimal, dependency-free SHA-256 implementation.
// For production use, swap this for OpenSSL/libsodium/Botan.
namespace {

class Sha256 {
public:
    Sha256() { reset(); }

    void update(const std::uint8_t* data, std::size_t len) {
        for (std::size_t i = 0; i < len; ++i) {
            buffer_[bufferLen_++] = data[i];
            if (bufferLen_ == 64) {
                transform(buffer_.data());
                bufferLen_ = 0;
            }
        }
        totalLen_ += len;
    }

    std::array<std::uint8_t, 32> finalize() {
        std::uint64_t bitLen = totalLen_ * 8;
        std::uint8_t pad = 0x80;
        update(&pad, 1);
        std::uint8_t zero = 0x00;
        while (bufferLen_ != 56) {
            update(&zero, 1);
        }
        for (int i = 7; i >= 0; --i) {
            std::uint8_t b = static_cast<std::uint8_t>((bitLen >> (i * 8)) & 0xFF);
            update(&b, 1);
        }
        std::array<std::uint8_t, 32> digest{};
        for (int i = 0; i < 8; ++i) {
            digest[i * 4 + 0] = static_cast<std::uint8_t>((h_[i] >> 24) & 0xFF);
            digest[i * 4 + 1] = static_cast<std::uint8_t>((h_[i] >> 16) & 0xFF);
            digest[i * 4 + 2] = static_cast<std::uint8_t>((h_[i] >> 8) & 0xFF);
            digest[i * 4 + 3] = static_cast<std::uint8_t>(h_[i] & 0xFF);
        }
        return digest;
    }

private:
    void reset() {
        h_ = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
              0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
        bufferLen_ = 0;
        totalLen_ = 0;
    }

    static std::uint32_t rotr(std::uint32_t x, std::uint32_t n) {
        return (x >> n) | (x << (32 - n));
    }

    void transform(const std::uint8_t* chunk) {
        static const std::uint32_t k[64] = {
            0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
            0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
            0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
            0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
            0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
            0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
            0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
            0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
        };
        std::uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            w[i] = (chunk[i * 4] << 24) | (chunk[i * 4 + 1] << 16) |
                   (chunk[i * 4 + 2] << 8) | (chunk[i * 4 + 3]);
        }
        for (int i = 16; i < 64; ++i) {
            std::uint32_t s0 = rotr(w[i-15], 7) ^ rotr(w[i-15], 18) ^ (w[i-15] >> 3);
            std::uint32_t s1 = rotr(w[i-2], 17) ^ rotr(w[i-2], 19) ^ (w[i-2] >> 10);
            w[i] = w[i-16] + s0 + w[i-7] + s1;
        }
        std::uint32_t a=h_[0],b=h_[1],c=h_[2],d=h_[3],e=h_[4],f=h_[5],g=h_[6],hh=h_[7];
        for (int i = 0; i < 64; ++i) {
            std::uint32_t S1 = rotr(e,6) ^ rotr(e,11) ^ rotr(e,25);
            std::uint32_t ch = (e & f) ^ (~e & g);
            std::uint32_t temp1 = hh + S1 + ch + k[i] + w[i];
            std::uint32_t S0 = rotr(a,2) ^ rotr(a,13) ^ rotr(a,22);
            std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            std::uint32_t temp2 = S0 + maj;
            hh=g; g=f; f=e; e=d+temp1; d=c; c=b; b=a; a=temp1+temp2;
        }
        h_[0]+=a; h_[1]+=b; h_[2]+=c; h_[3]+=d;
        h_[4]+=e; h_[5]+=f; h_[6]+=g; h_[7]+=hh;
    }

    std::array<std::uint32_t, 8> h_{};
    std::array<std::uint8_t, 64> buffer_{};
    std::size_t bufferLen_ = 0;
    std::uint64_t totalLen_ = 0;
};

std::string toHex(const std::array<std::uint8_t, 32>& digest) {
    std::ostringstream oss;
    for (auto byte : digest) {
        oss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(byte);
    }
    return oss.str();
}

} // namespace

namespace gitcad {

ObjectStore::ObjectStore(std::filesystem::path repoRoot)
    : repoRoot_(std::move(repoRoot)) {}

bool ObjectStore::init() {
    if (std::filesystem::exists(objectsDir())) {
        return false;
    }
    std::filesystem::create_directories(objectsDir());
    return true;
}

ObjectId ObjectStore::hashBytes(const std::vector<std::uint8_t>& data) {
    Sha256 sha;
    sha.update(data.data(), data.size());
    return toHex(sha.finalize());
}

std::filesystem::path ObjectStore::objectsDir() const {
    return repoRoot_ / ".gitcad" / "objects";
}

std::filesystem::path ObjectStore::pathForObject(const ObjectId& id) const {
    if (id.size() < 3) {
        throw std::invalid_argument("Invalid object id: " + id);
    }
    return objectsDir() / id.substr(0, 2) / id.substr(2);
}

ObjectId ObjectStore::writeBlob(const std::filesystem::path& filePath) {
    std::ifstream file(filePath, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Cannot open file: " + filePath.string());
    }
    std::vector<std::uint8_t> data(
        (std::istreambuf_iterator<char>(file)),
        std::istreambuf_iterator<char>());
    return writeBlob(data);
}

ObjectId ObjectStore::writeBlob(const std::vector<std::uint8_t>& data) {
    ObjectId id = hashBytes(data);
    auto path = pathForObject(id);

    if (std::filesystem::exists(path)) {
        return id; // deduplication: identical content already stored
    }

    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(data.data()),
              static_cast<std::streamsize>(data.size()));
    return id;
}

std::optional<std::vector<std::uint8_t>> ObjectStore::readBlob(const ObjectId& id) const {
    auto path = pathForObject(id);
    if (!std::filesystem::exists(path)) {
        return std::nullopt;
    }
    std::ifstream file(path, std::ios::binary);
    return std::vector<std::uint8_t>(
        (std::istreambuf_iterator<char>(file)),
        std::istreambuf_iterator<char>());
}

bool ObjectStore::exists(const ObjectId& id) const {
    return std::filesystem::exists(pathForObject(id));
}

} // namespace gitcad