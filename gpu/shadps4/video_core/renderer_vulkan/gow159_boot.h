// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <initializer_list>
#include <cstdint>
#include <string_view>

namespace Gow159 {
inline bool eligible(std::string_view model, bool upscaling, bool spatial, bool disabled) {
    return !upscaling && !spatial && !disabled &&
           (model.ends_with("Adreno (TM) 830") || model.ends_with("Adreno 830"));
}

// Updated by the present scheduler only after a completed SDR transfer.
// Do not interpret the initial black loading frames as a failed resolve.
inline std::atomic<unsigned> dark_sdr{};
inline void display(unsigned n, unsigned peak) {
    dark_sdr.store(n >= 256 && peak == 0 ? n : 0, std::memory_order_release);
}

struct Pair {
    static constexpr unsigned count = 15;
    unsigned scene{}, peak{};
    explicit Pair(const std::uint32_t* words) {
        for (unsigned i = 0; i < count; ++i) {
            // Scene R10 is fourth-root luminance. Neutral chroma by itself
            // is not evidence of a lit scene. Output is RGB10 plus alpha.
            scene += (words[i] & 1023u) >= 192u;
            for (unsigned shift : {0u, 10u, 20u}) {
                const unsigned c = (words[i+count] >> shift) & 1023u;
                if (c > peak) peak = c;
            }
        }
    }
    bool lost() const { return scene >= 8 && peak == 0; }
};

// One producer (the dispatch recorder), one asynchronous completion per
// probe. Keep the decision local to this pipeline and its startup window.
struct Boot {
    enum Result : unsigned { Idle, Pending, Healthy, Lost };
    std::atomic<unsigned> result{Idle};
    unsigned serial{}, failures{}, remaining{};
    unsigned issued{};
    bool attempted{};

    bool next(bool compatible) {
        if (serial > 832) return false;
        ++serial;
        if (!compatible || serial > 832) {
            failures = remaining = 0;
            result.store(Idle);
            return false;
        }
        const auto ready = result.load(std::memory_order_acquire) & 3u;
        if (ready == Lost || ready == Healthy) {
            result.store(Idle);
            failures = ready == Lost && serial - issued <= 12 ? failures+1 : 0;
            const unsigned dark = dark_sdr.load(std::memory_order_acquire);
            if (failures >= 2 && !attempted && dark && serial >= 256 && serial <= dark+160) {
                remaining = 2;
                attempted = true;
            }
        }
        if (!remaining) return false;
        --remaining;
        return true;
    }
    bool request(bool verify = false) {
        if (serial < 160 || serial > 800 || (!verify && serial % 32) || result.load() != Idle) return false;
        // One reference pair on a healthy startup. More transfers require
        // evidence of a black display from the existing presenter samples.
        if (!verify && serial != 160 && !dark_sdr.load(std::memory_order_acquire)) return false;
        if (issued && serial != issued+32) failures = 0;
        issued = serial;
        result.store((serial << 2) | Pending);
        return true;
    }
    void complete(unsigned ticket, bool lost) {
        unsigned pending = (ticket << 2) | Pending;
        result.compare_exchange_strong(pending, lost ? Lost : Healthy);
    }
};
} // namespace Gow159
