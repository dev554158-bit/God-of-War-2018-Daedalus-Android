// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include "gow109_recipes.h"

namespace Gow166 {
namespace fs=std::filesystem;
struct Plan {
    fs::path directory;
    unsigned keys{};
};

inline bool Folder(const fs::path& path) {
    std::error_code ec;
    return fs::is_directory(fs::symlink_status(path,ec)) && !ec;
}

// A replay plan is a read-only source for a separate offline process.
// The native driver cache, executable handles and permutation numbering
// of the source must never be installed into the destination.
template<class Profile>
Plan Find(const fs::path& runtime, const Profile& active, const std::string& title,
          unsigned local, unsigned key_version, unsigned meta_version, unsigned shader_version) {
    const auto here=runtime.parent_path();
    const auto root=here.parent_path();
    if (title!="CUSA07408" && title!="CUSA07410" && title!="CUSA07411" && title!="CUSA07412")
        return {};
    auto matches=[](const Profile& profile,const fs::path& bucket) {
        const auto name=bucket.filename().string();
        const auto& id=profile.gow_cache_identity;
        return Gow109::Bucket(bucket) && std::equal(id.begin(),id.end(),name.begin(),name.end());
    };
    if (runtime.filename()!="runtime" || root.filename()!="gpu-r106" ||
        !matches(active,here) || !Folder(here) || !Folder(runtime)) return {};
    Plan best{};
    std::error_code ec;
    for (fs::directory_iterator it(root,ec),end; !ec && it!=end; it.increment(ec)) {
        const auto bucket=it->path();
        if (bucket==here || !Gow109::Bucket(bucket) || !Folder(bucket)) continue;
        const auto cache=bucket/"runtime"/"cache";
        const auto dir=cache/title;
        if (!Folder(bucket/"runtime") || !Folder(cache) || !Folder(dir)) continue;
        std::error_code err;
        const auto marker=dir/"profile.bin";
        if (!fs::is_regular_file(fs::symlink_status(marker,err)) || err ||
            fs::file_size(marker,err)!=sizeof(Profile) || err) continue;
        Profile other{};
        std::ifstream profile(marker,std::ios::binary);
        if (!profile.read(reinterpret_cast<char*>(&other),sizeof(other)) || !matches(other,bucket))
            continue;
        // Ignore only the path tag for an isolated rebuild. The live renderer's
        // strict equality check and database remain completely unchanged.
        other.gow_cache_identity=active.gow_cache_identity;
        if (other!=active) continue;
        unsigned keys=0,meta=0,modules=0;
        bool ok=true;
        for (fs::directory_iterator row(dir,err),last; !err && row!=last; row.increment(err)) {
            const auto path=row->path();
            const auto ext=path.extension();
            if (ext!=".key" && ext!=".meta" && ext!=".spv") continue;
            const auto n=row->file_size(err);
            if (err || n<16 || n>(16u<<20) || !fs::is_regular_file(row->symlink_status(err)) || err) {
                ok=false;
                break;
            }
            std::uint32_t h[2]{};
            std::ifstream data(path,std::ios::binary);
            if (!data.read(reinterpret_cast<char*>(h),sizeof(h))) {ok=false;break;}
            if (ext==".key") {
                ok=h[0]==key_version && h[1]<=1 && (h[1] ? n==16 : n>16) && ++keys<=183500;
            } else if (ext==".meta") {
                ok=n>=24 && h[0]==meta_version && h[1]==shader_version && ++meta<=183500;
            } else {
                ok=n>=20 && n%4==0 && h[0]==0x07230203 && ++modules<=183500;
            }
            if (!ok) break;
        }
        if (ok && !err && meta && modules && keys>local && keys>best.keys)
            best={dir,keys};
    }
    return ec ? Plan{} : best;
}
}
