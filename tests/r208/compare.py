"""Host benchmark, no title data or Android build. Requires g++ and libxxhash.so.0.
Uses aggregate counts from 18 heavy reports. The binding sequence, cache misses,
five-image sets, ring placement and layout transitions are synthetic. CPU time
covers only these operations, never driver execution or the whole frame.
"""
from pathlib import Path
from tempfile import TemporaryDirectory
import shutil, subprocess as sp, sys, re

test=Path(__file__).resolve().parent
root=test.parents[1]
rel=Path("gpu/shadps4/video_core/renderer_vulkan")
src=root/rel
patches=root/'tools/android/bionic'
work=TemporaryDirectory()
tmp=Path(work.name)
d=tmp/rel
d.mkdir(parents=True)
old=tmp/'original'
old.mkdir()
names=['vk_rasterizer.cpp','vk_rasterizer.h','vk_pipeline_common.cpp','gow61_desc.h','gow59_push.h']
names+=['vk_draw_pipe.h','gow138_wait.h','region_manager.h']
for name in names:
 for prefix in [rel,rel.parent/'amdgpu',rel.parent/'buffer_cache']:
  if (root/prefix/name).exists():
   (tmp/prefix).mkdir(parents=True,exist_ok=True)
   shutil.copy2(root/prefix/name,tmp/prefix/name)
for rev in "parallel r54 r55 r56 r57 r59 r60 r61 r68 r82 r83 r84 r86 r92 r93 r122 r130 r137 r138 r140 r141 r142 r143 r144 r145 r146 r147 r150 r151 r152 r153 r154 r156 r157 r158 r159 r160 r165 r167 r168 r169 r170 r171 r173 r175 r180 r181 r188 r208".split():
 if rev=='r208':
  for n in ['vk_pipeline_common.cpp','vk_draw_pipe.h','region_manager.h']:
   shutil.copy2(next(tmp.glob('gpu/**/'+n)),old/n)
 sp.run(['git','apply',*(['--recount'] if rev=='parallel' else []),
         *['--include=*/'+n for n in names],patches/f'gow2018-{rev}.patch'],cwd=tmp,check=True)
# FPS, draws, recorder CPU ms, frame count, descriptor calls/frame,
# writes/call, omitted fraction, partial fraction, texture lookups/draw,
# texture miss fraction, inline copies/frame
stats=[
 (41.0, 3948.0, 3740.0, 205.0, 4155.941463, 15.110319, 0.481316, 0.795931, 0.538848, 0.407325, 2022.341463),
 (28.1, 6092.0, 3680.0, 141.0, 5345.134752, 14.934839, 0.343435, 0.680369, 0.7278, 0.608944, 3926.177305),
 (27.5, 8039.0, 4580.0, 138.0, 7360.927536, 15.211711, 0.522629, 0.833239, 0.534034, 0.39463, 5379.862319),
 (25.7, 7871.0, 4470.0, 129.0, 6350.387597, 15.17915, 0.496988, 0.81643, 0.528812, 0.443001, 7343.472868),
 (36.8, 4453.0, 4420.0, 185.0, 4073.859459, 15.086619, 0.49057, 0.812974, 0.521802, 0.431239, 5444.956757),
 (40.7, 3692.0, 4250.0, 204.0, 2570.039216, 15.169845, 0.375122, 0.721434, 0.65728, 0.655581, 4451.083333),
 (36.3, 4493.0, 4420.0, 182.0, 2160.527473, 15.234511, 0.351535, 0.706268, 0.619465, 0.618949, 5397.956044),
 (25.7, 6509.0, 4630.0, 129.0, 6858.418605, 15.185388, 0.524714, 0.832243, 0.529379, 0.399282, 8866.875969),
 (23.8, 7323.0, 4550.0, 119.0, 6884.033613, 15.326869, 0.505502, 0.821175, 0.544187, 0.437334, 10517.302521),
 (36.5, 4551.0, 4440.0, 183.0, 3044.021858, 15.261053, 0.351152, 0.6887, 0.643665, 0.63922, 7340.120219),
 (28.3, 6304.0, 4490.0, 142.0, 4845.971831, 15.544414, 0.377387, 0.674866, 0.688109, 0.545874, 9927.43662),
 (41.2, 3356.0, 4260.0, 206.0, 1749.747573, 15.415247, 0.327501, 0.646719, 0.726143, 0.590894, 3227.820388),
 (36.5, 4295.0, 4440.0, 183.0, 3760.262295, 15.327853, 0.470007, 0.781949, 0.630933, 0.510053, 4955.928962),
 (39.3, 3574.0, 4140.0, 197.0, 3825.705584, 16.068432, 0.461927, 0.749996, 0.709728, 0.536498, 5011.213198),
 (38.6, 3774.0, 4210.0, 193.0, 3395.647668, 15.352372, 0.411804, 0.726465, 0.707867, 0.608526, 5194.373057),
 (36.2, 4180.0, 4330.0, 181.0, 3620.773481, 15.317245, 0.445992, 0.774155, 0.596527, 0.518611, 4283.458564),
 (40.1, 3274.0, 3930.0, 200.0, 3932.16, 15.217945, 0.424788, 0.738293, 0.653951, 0.492016, 4379.41),
 (37.5, 4141.0, 4350.0, 188.0, 1568.680851, 15.331791, 0.367408, 0.679939, 0.74081, 0.597833, 5231.37766),
]
def func(root,name):
 s=(root/'vk_pipeline_common.cpp').read_text()
 a=s.index('    bool eligible61='); b=s.index('    bool apply61=',a)
 c=s.index('    std::span<const vk::WriteDescriptorSet> active_writes',b);e=s.index('    if (!IsCompute())',c)
 return '''__attribute__((noinline)) Result '''+name+'''(Desc61& dc61, std::span<const Binding61> defs, std::span<vk::WriteDescriptorSet> set_writes,Scheduler& scheduler,bool enable61=true,uint64_t joins208=0){
 bool uses_push_descriptors=true;
 auto IsCompute=[] {return false;};
'''+s[a:b]+'''    bool apply61=enable61;
'''+s[c:e]+('    bool packed208=false;\n' if name=='base' else '')+'''
 if(active_writes.empty())return {{},delta61};
 const auto writes=packed208 ? active_writes : Gow125::Pack(active_writes,[&](size_t n,size_t a){return scheduler.AllocatePacket125(n,a);});
 return {writes,delta61};
}
'''
(tmp/'run.inc').write_text(func(old,'base')+func(d,'candidate'))
p=(d/'vk_rasterizer.cpp').read_text(); h=(d/'vk_rasterizer.h').read_text()
f=h[h.index('    const RingBinding* FindRingBinding'):h.index('    std::unique_ptr<ConstantRing>')]
setup=p[p.index('    const RingBinding* cursor208'):p.index('    for (u32 buffer_index',p.index('    const RingBinding* cursor208'))]
step=p[p.index('        const RingBinding* ring = nullptr;'):p.index('        if (ring) {',p.index('        const RingBinding* ring = nullptr;'))]
prep=(src/'vk_draw_prep.h').read_text()
hashfn=prep[prep.index('inline u64 ImageDescHash'):prep.index('\n}',prep.index('inline u64 ImageDescHash'))+2]
s=(test/'work.cpp.in').read_text()
s=s[:s.index('int main()')]+'''
using u32=uint32_t; using u64=uint64_t;
namespace Shader {struct Info{u32 size;};struct ImageResource{bool is_written,is_depth,is_array;};}
namespace AmdGpu {using Image=std::array<u64,4>;}
'''+hashfn+'''
extern "C" u64 XXH3_64bits(const void*,size_t);
extern "C" u64 XXH3_64bits_withSeed(const void*,size_t,u64);
struct RingBinding {u32 index,size;u64 offset,address;};
struct Rings{
 struct RingStage{const Shader::Info* info;RingBinding* bindings;u32 count;};
 RingStage ring_stages[2];u32 num_ring_stages=2;
'''+f+'''
 template<bool fast> __attribute__((noinline)) u64 bind(const Shader::Info& stage)const{
 u64 ch=0;
'''+setup+'''
 for(unsigned buffer_index=0;buffer_index<stage.size;buffer_index++){
 const RingBinding* found=nullptr;
 if constexpr (fast) {
'''+step+'''
 found=ring;
 }else found=FindRingBinding(stage,buffer_index);
 ch+=found ? found->offset : buffer_index;
 }
 return ch;
 }
};
struct Set{u64 key{},generation{};u64 hashes[16];char pad[784];};
struct Tx{
 std::vector<Set> bank=std::vector<Set>(16384);
 std::vector<AmdGpu::Image> input=std::vector<AmdGpu::Image>(65536);
 Tx(){std::mt19937_64 rng(27);for(auto& x:input)for(auto& y:x)y=rng();}
 template<bool fast> __attribute__((noinline)) u64 lookup(unsigned id,unsigned n,bool miss,const u64* pre=nullptr){
   u64 hashes[16];Shader::ImageResource res{};
   auto* in=&input[id%65520];
   for(unsigned i=0;i<n;i++)hashes[i]=fast && pre?pre[i]:fast?ImageDescHash(in[i],res):XXH3_64bits(&in[i],32);
   u64 key=XXH3_64bits_withSeed(hashes,8*n,93);
   auto* s=&bank[(key>>1)%bank.size()];
   if constexpr(fast) if(s->key!=key){auto& alt=bank[(key>>33)%bank.size()];if(alt.key==key || (s->key&&!alt.key))s=&alt;}
   bool hit=s->key==key&&!memcmp(hashes,s->hashes,n*8);
   if(!hit){s->key=key;memcpy(s->hashes,hashes,n*8);}
   // Equal miss schedule on both sides. Do not credit unobserved cache hits.
   u64 v=0;
   if(miss)for(unsigned i=0;i<n;i++)v+=pre?pre[i]:fast?s->hashes[i]:ImageDescHash(in[i],res);
   return v;
 }
};
struct Profile{int draws,calls;double writes,partial,omitted,lookups,miss,copies;};
Profile profiles[]={
'''+''.join('{%s,%d,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f},\n'%(int(x[1]),round(x[4]),x[5],x[7],x[6],x[8],x[9],x[10]) for x in stats)+'''};
struct Row{u32 layout,size,mask,id;bool miss,tex;RingBinding rings[8];u32 count;};
std::vector<Row> rows;
void init(Profile p,int seed){
 std::mt19937 g(seed);rows.clear();u32 layout=0;
 for(int i=0;i<8*p.calls;i++){
 auto coin=[&](double prob){return g()%100000<prob*100000;};
 if(!coin(p.partial))++layout;
 Row r{};r.layout=layout;r.size=15+coin(p.writes-15);r.mask=1;
 for(int j=1;j<9;j++)if(coin((p.writes*(1-p.omitted/p.partial)-1)/8))r.mask|=1<<j;
 r.id=coin(p.miss)?g()%64000:g()%500;r.miss=coin(p.miss);r.tex=coin(p.lookups*p.draws/p.calls);
 for(u32 j=0;j<7;++j)if(coin(p.copies/p.calls/7))r.rings[r.count++]={j,128,g()%10000,0};
 rows.push_back(r);
 }
}
template<bool fast> double fullrun(Tx& tex,int reps,u64& digest_out){
 Scheduler sched;Desc61 dc{};Case x{};x.init(16,0);W ww[64];Shader::Info stages[]={{7},{1}};u64 sig=0;
 auto start=now();
 for(int k=0;k<reps;k++)for(auto& r:rows){
  const Rings rr{{{&stages[0],r.rings,r.count},{&stages[1],nullptr,0}}};
  sig+=rr.bind<fast>(stages[0])+rr.bind<fast>(stages[1]);
  if(r.tex)sig+=tex.lookup<fast>(r.id,5,r.miss);
  x.defs[0][3]=r.layout;
  for(int j=0;j<8;j++)if(r.mask&(1<<j))x.buf[j][0].offset+=256;
  if(r.mask&256)x.img[8][0].imageView++;
  memcpy(ww,x.orig,r.size*sizeof(W));
  auto out=(fast?candidate:base)(dc,{x.defs.data(),r.size},{ww,r.size},sched,true,0);
  asm volatile(""::"r"(out.active.data()):"memory");sig+=out.delta.mask;
 }
 digest_out=sig;
 return (now()-start)*1e-6/reps/8;
}
int main(){correctness();Tx ta,tb;int i=0;for(auto p:profiles){
 init(p,42+i);std::vector<double> a,b,ds;u64 ca,cb;
 for(int j=-2;j<17;j++){
 double x,y;
 if(j%2){x=fullrun<false>(ta,1,ca);y=fullrun<true>(tb,1,cb);}
 else{y=fullrun<true>(tb,1,cb);x=fullrun<false>(ta,1,ca);}
 assert(ca==cb);if(j<0)continue;
 a.push_back(x);b.push_back(y);ds.push_back(x-y);}
 for(auto* v:{&a,&b,&ds})std::sort(v->begin(),v->end());
 printf("%d %d %d %.4f %.4f %.4f %.4f %.4f %.2f\\n",++i,p.draws,p.calls,a[8],b[8],ds[8],ds[1],ds[15],100*ds[8]/a[8]);fflush(stdout);}
}
'''
(tmp/'extended.cpp').write_text(s)

if len(sys.argv)>1:
 for directory,name in [(old,'Before'),(d,'After')]:
  code=(directory/'vk_draw_pipe.h').read_text().replace('namespace Vulkan','namespace '+name)
  (tmp/(name.lower()+'.h')).write_text(re.sub(r'^#include ".*?"','',code,flags=re.M))
 shutil.copy2(d.parent/'amdgpu/gow138_wait.h',tmp/'gow138_wait.h')
 bit=(root/'gpu/shadps4/common/bit_array.h').read_text().replace('#include "common/types.h"','')
 (tmp/'bits.h').write_text(bit)
 mem=(test/'memory.cpp.in').read_text()
 for directory,label in [(old,'Before'),(d.parent/'buffer_cache','After')]:
  h=(directory/'region_manager.h').read_text()
  start=h.index('        RegionBits mask(bits, start_page, end_page);') if label=='Before' else h.index('        // Under the region lock CPU')
  end=h.index('\n    }',start)
  mem=mem.replace('@'+label+'@',h[start:end])
 (tmp/'memory.inc').write_text(mem)
 resource=(root/'gpu/shadps4/shader_recompiler/resource.h').read_text()
 (tmp/'sharp209.inc').write_text('using u16=uint16_t;\n'+resource[resource.index('using SharpLocation'):resource.index('enum class SharpFetchPostOp')])
 shutil.copy2(test/'stages209.inc',tmp/'stages209.inc')
 (tmp/'pipe.cpp').write_text(s[:s.index('int main()')]+(test/'pipe.cpp.in').read_text())
 sp.run(['g++','-std=c++20','-O3','-pthread','-I',tmp,'-I',d,'-I',src,tmp/'pipe.cpp','-l:libxxhash.so.0','-o',tmp/'pipe'],check=True)
 sp.run([tmp/'pipe',*sys.argv[1:]],check=True,timeout=120)
 sys.exit(0)

for name in ['work','extended']:
 source=tmp/'extended.cpp' if name=='extended' else test/'work.cpp.in'
 sp.run(['g++','-std=c++20','-O3','-I',tmp,'-I',d,'-I',src,'-x','c++',source,
         '-l:libxxhash.so.0','-o',tmp/name],check=True)
 if name=='extended':
  print("profile draws calls base_ms candidate_ms paired_saving_ms p10 p90 saving_pct",flush=True)
 sp.run([tmp/name],check=True)
