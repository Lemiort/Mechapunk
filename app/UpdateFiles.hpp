#pragma once

// The update's files (task AJ5, decision 14; decision 20): the hash check
// and the staging, header-only like UserData.hpp - the game reaches them
// through Updater.cpp and layout_tests reads them without linking it. The
// zip comes out with miniz, the conan library decision 14 named in place of
// the tar.exe decision 11 chose; the hash is the tree's own SHA256, because
// no conan recipe fits it (picohash is absent from conan-center and openssl
// does not build under mingw). Decision 20 gives every install its own
// update folder under the user data directory - update/<key>, the key a
// short SHA256 of the install folder's path - so two installs never share a
// marker, a staging or a zip, and the game cleans what an applied update
// leaves behind (the zip once the staging stands, the staging once the
// apply lands - the kit's RemoveStaging).

#include <miniz/miniz.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace mechapunk {

// The names the update folder's files carry (decision 10): the marker the
// updater exe looks for, the staging folder the zip lands in.
inline constexpr const char* kUpdateMarkerName = "pending";
inline constexpr const char* kUpdateStagingName = "staging";
// The updater exe's name in the install folder (decision 14): the game
// spawns it by this name at clean exit. The kit reads its own name from the
// process, so this is the game side's half of the contract.
inline constexpr const char* kUpdaterExeName = "mechapunk-update.exe";

// SHA256 (decision 14), the published algorithm in the tree: the state, the
// block accumulator and the compression rounds, chunked over the file so a
// tens-of-megabytes zip keeps the memory flat.
namespace detail {

inline constexpr std::uint32_t ShaRotate(std::uint32_t value, int bits) {
    return (value >> bits) | (value << (32 - bits));
}

inline constexpr std::uint32_t kSha256K[64] = {
    0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U, 0x3956c25bU,
    0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U, 0xd807aa98U, 0x12835b01U,
    0x243185beU, 0x550c7dc3U, 0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U,
    0xc19bf174U, 0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU,
    0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU, 0x983e5152U,
    0xa831c66dU, 0xb00327c8U, 0xbf597fc7U, 0xc6e00bf3U, 0xd5a79147U,
    0x06ca6351U, 0x14292967U, 0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU,
    0x53380d13U, 0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
    0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U, 0xd192e819U,
    0xd6990624U, 0xf40e3585U, 0x106aa070U, 0x19a4c116U, 0x1e376c08U,
    0x2748774cU, 0x34b0bcb5U, 0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU,
    0x682e6ff3U, 0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U,
    0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U,
};

struct Sha256 {
    std::uint32_t state[8] = {0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U,
                              0xa54ff53aU, 0x510e527fU, 0x9b05688cU,
                              0x1f83d9abU, 0x5be0cd19U};
    std::uint64_t bitCount = 0;
    std::uint8_t block[64]{};
    std::size_t blockFill = 0;

    void Compress(const std::uint8_t* data) {
        std::uint32_t words[64];
        for (int index = 0; index < 16; ++index) {
            words[index] = (static_cast<std::uint32_t>(data[index * 4]) << 24) |
                           (static_cast<std::uint32_t>(data[index * 4 + 1]) << 16) |
                           (static_cast<std::uint32_t>(data[index * 4 + 2]) << 8) |
                           static_cast<std::uint32_t>(data[index * 4 + 3]);
        }
        for (int index = 16; index < 64; ++index) {
            const std::uint32_t previous = words[index - 15];
            const std::uint32_t second = words[index - 2];
            const std::uint32_t smallSigma =
                ShaRotate(previous, 7) ^ ShaRotate(previous, 18) ^
                (previous >> 3);
            const std::uint32_t bigSigma =
                ShaRotate(second, 17) ^ ShaRotate(second, 19) ^ (second >> 10);
            words[index] = words[index - 16] + smallSigma + words[index - 7] +
                           bigSigma;
        }
        std::uint32_t working[8];
        std::copy(std::begin(state), std::end(state), std::begin(working));
        for (int index = 0; index < 64; ++index) {
            const std::uint32_t upper = ShaRotate(working[4], 6) ^
                                        ShaRotate(working[4], 11) ^
                                        ShaRotate(working[4], 25);
            const std::uint32_t choice =
                (working[4] & working[5]) ^ ((~working[4]) & working[6]);
            const std::uint32_t temporary = working[7] + upper + choice +
                                            kSha256K[index] + words[index];
            const std::uint32_t lower = ShaRotate(working[0], 2) ^
                                        ShaRotate(working[0], 13) ^
                                        ShaRotate(working[0], 22);
            const std::uint32_t majority =
                (working[0] & working[1]) ^ (working[0] & working[2]) ^
                (working[1] & working[2]);
            working[7] = working[6];
            working[6] = working[5];
            working[5] = working[4];
            working[4] = working[3] + temporary;
            working[3] = working[2];
            working[2] = working[1];
            working[1] = working[0];
            working[0] = temporary + lower + majority;
        }
        for (int index = 0; index < 8; ++index) {
            state[index] += working[index];
        }
    }

    void Update(const std::uint8_t* data, std::size_t size) {
        bitCount += static_cast<std::uint64_t>(size) * 8;
        while (size > 0) {
            const std::size_t take = std::min(size, 64 - blockFill);
            std::copy(data, data + take, block + blockFill);
            blockFill += take;
            data += take;
            size -= take;
            if (blockFill == 64) {
                Compress(block);
                blockFill = 0;
            }
        }
    }

    void Finish(std::uint8_t digest[32]) {
        // The padding: a 1 bit, zeros up to 56 bytes into the block, then
        // the message length in bits, big-endian.
        const std::uint64_t bits = bitCount;
        block[blockFill++] = 0x80;
        if (blockFill > 56) {
            std::fill(block + blockFill, block + 64, 0);
            Compress(block);
            blockFill = 0;
        }
        std::fill(block + blockFill, block + 56, 0);
        for (int index = 0; index < 8; ++index) {
            block[56 + index] =
                static_cast<std::uint8_t>(bits >> (56 - index * 8));
        }
        Compress(block);
        for (int index = 0; index < 8; ++index) {
            digest[index * 4] = static_cast<std::uint8_t>(state[index] >> 24);
            digest[index * 4 + 1] = static_cast<std::uint8_t>(state[index] >> 16);
            digest[index * 4 + 2] = static_cast<std::uint8_t>(state[index] >> 8);
            digest[index * 4 + 3] = static_cast<std::uint8_t>(state[index]);
        }
    }
};

}  // namespace detail

// The install's update folder key (decision 20): the first 16 hex characters
// of the SHA256 of the install folder's absolute path, so every install
// stands under its own key and two installs sharing the user data directory
// never share an update's files. The same folder keys the same everywhere -
// the path the OS hands the exe is stable - and the hash keeps the key a
// fixed-length name that is safe as a folder anywhere. A renamed folder
// keys anew: the check re-stages and the install updates on from there.
// REQ-239
[[nodiscard]] inline std::string UpdateFolderKey(
        const std::filesystem::path& installDir) {
    std::error_code ec;
    const std::filesystem::path absolute =
        std::filesystem::weakly_canonical(installDir, ec);
    const std::u8string text = (ec ? installDir : absolute).u8string();
    detail::Sha256 sha;
    sha.Update(reinterpret_cast<const std::uint8_t*>(text.data()),
               text.size());
    std::uint8_t digest[32];
    sha.Finish(digest);
    static constexpr char kHex[] = "0123456789abcdef";
    std::string key;
    key.reserve(16);
    for (int index = 0; index < 8; ++index) {
        key.push_back(kHex[digest[index] >> 4]);
        key.push_back(kHex[digest[index] & 0x0F]);
    }
    return key;
}

// The install's update folder (decision 20): update/<key> under the user
// data directory, holding the marker, the staging and - only between the
// download and the staging - the zip and its .sha256.
[[nodiscard]] inline std::filesystem::path UpdateDirectoryFor(
        const std::filesystem::path& userDataDir,
        const std::filesystem::path& installDir) {
    return userDataDir / "update" / UpdateFolderKey(installDir);
}

// Sweeps the shared layout's leftovers (decision 20): the update folder's
// root once held one install's marker, staging folder, zips and hash dump,
// shared by every install; the per-install folders now stand under it, and
// these old-layout names go. The per-install folders - hex keys - do not
// match any of the names and are left alone. Best effort: the sweep never
// fails the check that runs it.
inline void SweepOldUpdateLayout(const std::filesystem::path& updateRoot) {
    std::error_code ec;
    for (std::filesystem::directory_iterator begin(updateRoot, ec), end{};
         begin != end; begin.increment(ec)) {
        if (ec) {
            break;
        }
        const std::string name = begin->path().filename().string();
        const bool zip = name.size() > 4 &&
                         name.compare(name.size() - 4, 4, ".zip") == 0;
        const bool hashFile = name.size() > 7 &&
                              name.compare(name.size() - 7, 7, ".sha256") == 0;
        if (zip || hashFile || name == "latest.json" ||
            name == kUpdateMarkerName || name == kUpdateStagingName) {
            std::filesystem::remove_all(begin->path(), ec);
        }
    }
}

// The SHA256 of a file as lower-case hex, nothing when the file cannot be
// read. The tree's own SHA256 (decision 14), chunked over the file.
[[nodiscard]] inline std::optional<std::string> ComputeFileSha256(
        const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return std::nullopt;
    }
    detail::Sha256 sha;
    std::vector<char> buffer(64 * 1024);
    while (file) {
        file.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize got = file.gcount();
        if (got <= 0) {
            break;
        }
        sha.Update(reinterpret_cast<const std::uint8_t*>(buffer.data()),
                   static_cast<std::size_t>(got));
    }
    if (!file.eof() && !file) {
        return std::nullopt;
    }
    std::uint8_t digest[32];
    sha.Finish(digest);
    static constexpr char kHex[] = "0123456789abcdef";
    std::string hex;
    hex.reserve(64);
    for (int index = 0; index < 32; ++index) {
        hex.push_back(kHex[digest[index] >> 4]);
        hex.push_back(kHex[digest[index] & 0x0F]);
    }
    return hex;
}

// The hash word in a .sha256 file's text: the first 64-character hex word,
// lower-cased, wherever the file puts it. The publish script (task AJ7)
// writes the hex - bare, or sha256sum-style "hex  filename", or
// PowerShell's Algorithm/Hash lines all read the same.
[[nodiscard]] inline std::string ParseHashWord(std::string_view text) {
    auto isHex = [](char character) {
        return (character >= '0' && character <= '9') ||
               (character >= 'a' && character <= 'f') ||
               (character >= 'A' && character <= 'F');
    };
    std::size_t index = 0;
    while (index < text.size()) {
        while (index < text.size() &&
               std::isspace(static_cast<unsigned char>(text[index]))) {
            ++index;
        }
        const std::size_t start = index;
        while (index < text.size() &&
               !std::isspace(static_cast<unsigned char>(text[index]))) {
            ++index;
        }
        const std::string_view word = text.substr(start, index - start);
        if (word.size() == 64 &&
            std::all_of(word.begin(), word.end(), isHex)) {
            std::string lowered(word);
            std::transform(lowered.begin(), lowered.end(), lowered.begin(),
                           [](char character) {
                               return static_cast<char>(
                                   std::tolower(static_cast<unsigned char>(character)));
                           });
            return lowered;
        }
    }
    return {};
}

// True when the zip's hash matches the .sha256 asset's (decision 10): a
// missing file, an unreadable hash or a mismatch all answer false, and the
// flow that asked deletes both files and logs.
[[nodiscard]] inline bool VerifyUpdateHash(
        const std::filesystem::path& zipPath,
        const std::filesystem::path& hashPath) {
    const std::optional<std::string> actual = ComputeFileSha256(zipPath);
    if (!actual) {
        return false;
    }
    std::ifstream hashFile(hashPath);
    const std::string text((std::istreambuf_iterator<char>(hashFile)),
                           std::istreambuf_iterator<char>());
    const std::string expected = ParseHashWord(text);
    return !expected.empty() && expected == *actual;
}

// The staging (decision 10, task AJ5, reworked by decision 14): the zip
// extracted into the staging folder - cleaned first, so an update stages
// over what an earlier attempt left - then the marker the updater exe looks
// for. The payload inside the staging folder is the updater's business
// (UpdateApply.hpp); the staging just has to hold the zip's tree. False
// when the staging cannot be cleaned, the zip cannot be read or an entry
// cannot be written.
[[nodiscard]] inline bool StageUpdate(
        const std::filesystem::path& zipPath,
        const std::filesystem::path& stagingDir,
        const std::filesystem::path& markerPath) {
    std::error_code ec;
    std::filesystem::remove_all(stagingDir, ec);
    std::filesystem::create_directories(stagingDir, ec);
    if (ec) {
        return false;
    }

    // The zip in memory: tens of megabytes at most, and miniz reads it from
    // there entry by entry.
    std::ifstream zipFile(zipPath, std::ios::binary);
    if (!zipFile) {
        return false;
    }
    const std::vector<char> bytes((std::istreambuf_iterator<char>(zipFile)),
                                  std::istreambuf_iterator<char>());
    mz_zip_archive archive{};
    if (!mz_zip_reader_init_mem(&archive, bytes.data(), bytes.size(), 0)) {
        return false;
    }

    bool ok = true;
    const mz_uint entries = mz_zip_reader_get_num_files(&archive);
    for (mz_uint index = 0; ok && index < entries; ++index) {
        mz_zip_archive_file_stat stat{};
        if (!mz_zip_reader_file_stat(&archive, index, &stat) ||
            stat.m_is_directory) {
            continue;
        }
        // The entry's name as a relative path: a name reaching out of the
        // staging folder with ".." or an absolute one is no payload. The
        // name buffer is fixed, so its length is walked by hand.
        std::size_t nameLength = 0;
        while (nameLength < sizeof(stat.m_filename) &&
               stat.m_filename[nameLength] != '\0') {
            ++nameLength;
        }
        const std::string name(stat.m_filename, nameLength);
        std::filesystem::path relative(name);
        if (relative.empty() || relative.is_absolute() ||
            std::ranges::any_of(relative, [](const std::filesystem::path& part) {
                return part == "..";
            })) {
            ok = false;
            break;
        }
        const std::filesystem::path destination = stagingDir / relative;
        std::filesystem::create_directories(destination.parent_path(), ec);
        if (ec) {
            ok = false;
            break;
        }
        std::vector<char> content(static_cast<std::size_t>(stat.m_uncomp_size));
        if (!mz_zip_reader_extract_to_mem(&archive, index, content.data(),
                                          content.size(), 0)) {
            ok = false;
            break;
        }
        std::ofstream file(destination, std::ios::binary);
        file.write(content.data(), static_cast<std::streamsize>(content.size()));
        if (!file) {
            ok = false;
            break;
        }
    }
    mz_zip_reader_end(&archive);
    if (!ok) {
        return false;
    }

    // The marker: the updater exe waits for the game to exit, then mirrors
    // the staging payload over the install folder while the marker stands
    // (decision 14).
    std::ofstream marker(markerPath);
    if (!marker) {
        return false;
    }
    marker << "Mechapunk update staged; the updater applies it when the game "
              "closes.\n";
    return true;
}

}  // namespace mechapunk
