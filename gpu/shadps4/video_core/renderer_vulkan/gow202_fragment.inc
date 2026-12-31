// SPDX-License-Identifier: GPL-2.0-or-later
// Included in namespace Vulkan. Nothing here registers a guest module,
// recipe, or permutation. This object owns only an offline scratch shader.
namespace Offline202 {
struct Stats {
    u32 requests{}, source{}, donor{}, translation{}, bindings{}, specialization{}, emitted{}, built{}, reused{};
    ~Stats() {
        if (requests) std::fprintf(stderr,
            "GOW180 PS202 requests=%u missingCode=%u donorRejected=%u translationRejected=%u bindingRejected=%u specRejected=%u emitted=%u built=%u shared203=%u\n",
            requests,source,donor,translation,bindings,specialization,emitted,built,reused);
    }
};

struct Fragment {
    std::unique_ptr<Shader::Info> info;
    std::vector<u32> spv;
    u64 digest{};
    template<class Load>
    bool emit(const Gow180::Fragment202& f, Gow180::Bytes& key, Shader::Pools& pools,
              const Shader::Profile& profile, Load& load, Stats& stats) {
        ++stats.requests;
        const auto code=Shader::Wad137::Code175(f.seed);
        if (code.size_bytes()!=f.bytes || code.size()<3 || code.front()!=0xbeeb03ff ||
            code.back()!=0xbf810000 || HashCombine(f.seed,u64(0))!=f.id) {
            ++stats.source;
            return false;
        }
        Gow180::Bytes prior;
        load(f.donor,prior);
        if (prior.size()<500 || Gow180::Read(prior,0)!=(u64(Serialization::GowShaderVersion())<<32|12) ||
            Gow180::Read(prior,8)!=f.donor || Gow180::Read(prior,36)!=0 ||
            Gow180::Read(prior,452)!=0 || Gow180::Read(prior,460)!=0) {
            ++stats.donor;
            return false;
        }
        const size_t offset=500+16*f.buffers+24*f.images+f.samplers;
        if (prior.size()<offset+10336) { ++stats.donor; return false; }
        Gow202::Layout layout{std::span<const u8>(prior).subspan(offset,10336),f.flat,{}};
        if (!layout.valid(f.buffers,f.images,f.samplers)) { ++stats.donor; return false; }
        Shader::RuntimeInfo rt{};
        static_assert(sizeof(rt)==280);
        std::memcpy(&rt,f.runtime.data(),280);
        std::memcpy(&rt.hw.fs.color_buffers,key.data()+192,64);
        if (rt.sw_stage!=Shader::SwStage::Fragment || rt.hw_stage!=Shader::HwStage::Fragment ||
            rt.hw.fs.motion_vectors || rt.hw.fs.num_inputs>32 || rt.props.num_user_data>16 ||
            rt.props.num_allocated_vgprs>256) {
            ++stats.translation;
            return false;
        }
        Shader::ShaderParams params{std::span<const u32,16>(f.flat.data(),16),code,f.seed};
        info=std::make_unique<Shader::Info>(rt.hw_stage,rt.sw_stage,params);
        info->replay175=f.flat;
        info->layout202=&layout;
        SCOPE_EXIT { info->layout202=nullptr; };
        Shader::Gcn::FetchShaderSnapshot empty{};
        empty.info=info.get();
        Shader::Gcn::ScopedFetchShaderSnapshot guard(empty);
        const auto ir=Shader::TranslateProgram(code,pools,*info,rt,profile);
        if (info->invalid175 || info->translation_failed || info->has_fetch_shader ||
            !info->fmasks.empty()) {
            ++stats.translation;
            return false;
        }
        Shader::Backend::Bindings start{},end{};
        info->AddBindings(end);
        if (info->buffers.size()!=f.buffers || info->images.size()!=f.images ||
            info->samplers.size()!=f.samplers || end.user_data!=f.user ||
            end.unified!=f.buffers+f.images+f.samplers || end.buffer!=f.buffers) {
            ++stats.bindings;
            return false;
        }
        auto binding=start;
        auto binary=Shader::Backend::SPIRV::EmitSPIRV(profile,rt,ir,binding);
        if (binary.empty() || binary.front()!=0x07230203u || info->invalid175 ||
            info->translation_failed || binding!=end) {
            ++stats.translation;
            return false;
        }
        // Compare all active descriptors, including UBO classes, image formats,
        // modes and samplers. The PS input and output ABI was checked at selection.
        Shader::StageSpecialization spec(*info,rt,profile,start);
        Serialization::Archive ar;
        spec.Serialize(ar);
        auto data=ar.TakeOff();
        if (data.size()+24!=offset || prior.size()<24+data.size() ||
            std::memcmp(data.data()+292,prior.data()+316,data.size()-292)) {
            ++stats.specialization;
            return false;
        }
        u16 mask=0;
        const auto slots=std::min<u32>(profile.uniform_buffer_slots,info->buffers.size());
        for (u32 j=0;j<slots && j<16;++j) {
            const auto& desc=info->buffers[j];
            if (Shader::UniformBufferSizeLog2(profile,*info,desc,desc.GetSharp(*info),j))
                mask|=u16(1u<<j);
        }
        std::memcpy(key.data()+1600,&mask,2);
        digest=XXH3_64bits(binary.data(),binary.size()*4);
        spv=std::move(binary);
        ++stats.emitted;
        return true;
    }
};
}
