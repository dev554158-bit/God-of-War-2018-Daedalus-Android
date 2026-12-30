#include "gow180_plan.h"
#include <iostream>
extern "C" unsigned long long XXH3_64bits(const void*,std::size_t);
int main(int argc,char** argv) {
    if (argc!=2) return 2;
    auto hash=[](const Gow180::Bytes& b){return XXH3_64bits(b.data()+8,352);};
    Gow180::Sources inputs;
    Gow180::Bytes record(1612);
    while (std::cin.read(reinterpret_cast<char*>(record.data()),1612))
        inputs.Add(hash(record),record);
    std::ifstream plan(argv[1],std::ios::binary);
    for (const auto& candidate:inputs.Plan(plan,hash))
        std::cout.write(reinterpret_cast<const char*>(candidate.data()),candidate.size());
}
