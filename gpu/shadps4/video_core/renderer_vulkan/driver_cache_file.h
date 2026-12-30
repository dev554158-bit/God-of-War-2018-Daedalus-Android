// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "gow197_memory.h"
#include <array>
#include <cerrno>
#include <cstdio>
#include <limits>
#include <new>
#include <thread>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <span>
#include <vector>
#if defined(__linux__) || defined(__ANDROID__)
#include <fcntl.h>
#include <unistd.h>
#endif

namespace Vulkan::DriverCacheFile {
// Keep the diagnostic machine-readable for the launcher, including on allocation failure.
inline bool Failure(const char* phase, std::size_t bytes, int error, int vk = 0) {
    std::fprintf(stderr, "GOW_CACHE_ERROR phase=%s bytes=%zu errno=%d vk=%d (%s)\n",
                 phase, bytes, error, vk, error ? std::strerror(error) :
                 vk == -1 ? "VK_ERROR_OUT_OF_HOST_MEMORY" :
                 vk == -2 ? "VK_ERROR_OUT_OF_DEVICE_MEMORY" :
                 vk == -4 ? "VK_ERROR_DEVICE_LOST" :
                 vk == 5 ? "VK_INCOMPLETE" : vk ? "Vulkan error" : "invalid cache data");
    return false;
}
inline bool Fits(std::uintmax_t size) {
    return size >= 32 && size <= std::vector<std::uint8_t>().max_size() &&
           size <= std::uintmax_t(std::numeric_limits<std::streamsize>::max()) - 48;
}
inline bool MemoryAvailable(std::size_t size) {
    auto m=Gow197::Sample();
    return !m.known || size<=m.available;
}
template<class Read>
inline std::vector<std::uint8_t> Capture(Read read, bool live=false, Gow197::Memory (*sample)()=Gow197::Sample) {
    std::size_t lastCapacity = 0;
    unsigned stalled = 0;
    std::size_t reserve = 0;
    for (;;) {
        std::size_t size = 0;
        int result = read(&size, nullptr);
        // Growing snapshots are progress. Only count repeated incomplete
        // responses when a fresh query cannot increase the buffer.
        if ((!result || result == 5) && size > lastCapacity) {
            lastCapacity = size;
            stalled = 0;
        }
        if (!result && Fits(size)) {
            if (size < reserve) size = reserve;
            if (live) {
                const auto memory=sample();
                if (memory.defer(size)) {
                    std::fprintf(stderr,"GOW197 checkpoint deferred bytes=%zu availableMiB=%llu\n",
                        size,(unsigned long long)(memory.available>>20));
                    return {};
                }
            }
            std::vector<std::uint8_t> data;
            try {
                if (!live && !MemoryAvailable(size))
                    std::fprintf(stderr,"GOW_CACHE_WARNING phase=memory-estimate bytes=%zu\n",size);
                data.resize(size);
            } catch (const std::bad_alloc&) {
                Failure("allocate", size, ENOMEM);
                return {};
            }
            result = read(&size, data.data());
            if (!result && size >= 32 && size <= data.size()) {
                data.resize(size);
                return data;
            }
            if (result == 5 && stalled < 2 && Fits(data.size()+data.size()/4))
                reserve = data.size()+data.size()/4;
            if (result != 5 || ++stalled >= 3) {
                Failure("read", data.size(), 0, result);
                return {};
            }
        } else if (result != 5 || ++stalled >= 3) {
            Failure("query", size, !result && size >= 32 ? EOVERFLOW : 0, result);
            return {};
        }
        // VK_INCOMPLETE: discard partial bytes and query the new size.
        std::fprintf(stderr, "GOW_CACHE_RETRY phase=read bytes=%zu vk=5\n", size);
    }
}
struct Identity {
    std::uint32_t vendor{}, device{}, driver{};
    std::array<std::uint8_t, 16> uuid{};
};
inline std::uint64_t Checksum(std::span<const std::uint8_t> data) {
    std::uint64_t hash = 14695981039346656037ull;
    for (auto byte : data) { hash ^= byte; hash *= 1099511628211ull; }
    return hash;
}
inline bool ValidPayload(std::span<const std::uint8_t> data, const Identity& id) {
    if (data.size() < 32) return false;
    std::array<std::uint32_t, 4> header{};
    std::memcpy(header.data(), data.data(), 16);
    return header[0] >= 32 && header[0] <= data.size() && header[1] == 1 &&
           header[2] == id.vendor && header[3] == id.device &&
           std::memcmp(data.data() + 16, id.uuid.data(), 16) == 0;
}
inline std::vector<std::uint8_t> Header(std::span<const std::uint8_t> data, const Identity& id) {
    if (!ValidPayload(data, id)) return {};
    std::vector<std::uint8_t> out;
    out.reserve(48);
    const auto append = [&](auto value) {
        auto* bytes = reinterpret_cast<const std::uint8_t*>(&value);
        out.insert(out.end(), bytes, bytes + sizeof(value));
    };
    append(std::uint32_t{0x31434447}); // GDC1
    append(id.vendor); append(id.device); append(id.driver);
    out.insert(out.end(), id.uuid.begin(), id.uuid.end());
    append(std::uint64_t(data.size())); append(Checksum(data));
    return out;
}
inline std::vector<std::uint8_t> Encode(std::span<const std::uint8_t> data, const Identity& id) {
    auto out = Header(data,id);
    if (out.empty()) return {};
    out.insert(out.end(),data.begin(),data.end());
    return out;
}
inline bool Validate(std::span<const std::uint8_t> file,
                     std::span<const std::uint8_t> data, const Identity& id) {
    if (file.size() != 48 || data.size() < 32) return false;
    std::array<std::uint32_t, 4> header{};
    std::uint64_t size{}, hash{};
    std::memcpy(header.data(), file.data(), 16);
    std::memcpy(&size, file.data() + 32, 8); std::memcpy(&hash, file.data() + 40, 8);
    if (header != std::array<std::uint32_t, 4>{0x31434447, id.vendor, id.device, id.driver} ||
        std::memcmp(file.data() + 16, id.uuid.data(), 16) || size != data.size()) return false;
    return ValidPayload(data,id) && Checksum(data) == hash;
}
inline std::vector<std::uint8_t> Decode(std::span<const std::uint8_t> file, const Identity& id) {
    if (file.size() < 80) return {};
    const auto data = file.subspan(48);
    if (!Validate(file.first(48),data,id)) return {};
    return {data.begin(), data.end()};
}
inline std::vector<std::uint8_t> Load(const std::filesystem::path& path, const Identity& id) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) return {};
    const std::streamoff size = file.tellg();
    if (size < 80 || !Fits(size - 48)) return {};
    std::array<std::uint8_t,48> header{};
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(header.data()),header.size())) return {};
    std::uint64_t declared{};
    std::memcpy(&declared, header.data()+32, 8);
    if (declared != std::uint64_t(size - 48)) return {};
    std::vector<std::uint8_t> bytes;
    try {
        if (!MemoryAvailable(declared)) throw std::bad_alloc{};
        bytes.resize(declared);
    } catch (const std::bad_alloc&) {
        Failure("load", declared, ENOMEM);
        return {};
    }
    if (!file.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(bytes.size())) ||
        !Validate(header,bytes,id)) return {};
    return bytes;
}
// Verify the closed temporary file before replacing a good checkpoint.
// Compare in chunks instead of allocating another complete Vulkan cache.
inline bool Matches181(const std::filesystem::path& path, std::span<const std::uint8_t> data,
                       const Identity& id) {
    auto header=Header(data,id);
    if (header.empty()) return false;
    std::ifstream file(path,std::ios::binary);
    std::array<char,16384> buf{};
    if (!file.read(buf.data(),48) || std::memcmp(buf.data(),header.data(),48)) return false;
    while (!data.empty()) {
        const auto n=data.size()<buf.size()?data.size():buf.size();
        if (!file.read(buf.data(),n) || std::memcmp(buf.data(),data.data(),n)) return false;
        data=data.subspan(n);
    }
    return file.peek()==std::char_traits<char>::eof() && !file.bad();
}
inline bool Sync194(const std::filesystem::path& file) {
#if defined(__linux__) || defined(__ANDROID__)
    const int fd = ::open(file.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    int rc;
    do { rc = ::fsync(fd); } while (rc && errno == EINTR);
    const int err = errno;
    const int closed = ::close(fd);
    if (rc) errno = err;
    return !rc && !closed;
#else
    return true;
#endif
}
inline bool Save(const std::filesystem::path& path, std::span<const std::uint8_t> data,
                 const Identity& id, bool verify181=false) {
    const auto bytes = Header(data, id);
    if (bytes.empty() || !Fits(data.size())) return Failure("header", data.size(), 0);
    auto temporary = path;
    temporary += ".tmp";
    const auto dir = path.parent_path();
    const char* phase = "mkdir";
    auto write = [&]() -> int {
        std::error_code ec;
        phase = "mkdir";
        std::filesystem::create_directories(dir, ec);
        if (ec) return ec.value();
        phase = "open";
        errno = 0;
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        if (!file) return errno ? errno : EIO;
        phase = "write";
        if (!file.write(reinterpret_cast<const char*>(bytes.data()), bytes.size()) ||
            !file.write(reinterpret_cast<const char*>(data.data()), data.size()) ||
            !file.flush()) return errno ? errno : EIO;
        file.close();
        if (!file) return errno ? errno : EIO;
        if (verify181) {
            phase = "sync";
            if (!Sync194(temporary)) return errno ? errno : EIO;
            phase = "verify";
            errno = 0;
            if (!Matches181(temporary,data,id)) return errno ? errno : EIO;
        }
        phase = "rename";
        std::filesystem::rename(temporary, path, ec);
        return ec.value();
    };
    for (int attempt = 0; ; ++attempt) {
        int err = write();
        if (!err) break;
        std::error_code ignored;
        if (std::filesystem::is_regular_file(temporary, ignored))
            std::filesystem::remove(temporary, ignored);
        if (attempt >= 2 || (err != EINTR && err != EAGAIN && err != EBUSY && err != EIO &&
                             err != ENOSPC && err != EMFILE))
            return Failure(phase, data.size(), err);
        std::fprintf(stderr, "GOW_CACHE_RETRY phase=%s bytes=%zu errno=%d\n",phase,data.size(),err);
        std::this_thread::sleep_for(std::chrono::milliseconds(50 << attempt));
    }
    // The new file is already visible. Never rewrite it just to retry directory sync.
    if (verify181 && !Sync194(dir) && !Sync194(dir))
        std::fprintf(stderr,"GOW_CACHE_WARNING phase=directory-sync bytes=%zu errno=%d\n",data.size(),errno);
    return true;
}
} // namespace Vulkan::DriverCacheFile
