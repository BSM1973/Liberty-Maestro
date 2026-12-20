#pragma once
#include <set>
#include <cstddef>
#include <string>
#include <utility>
namespace maestro::scan {
struct Inventory {
    std::set<std::pair<std::string,std::string>> candidates;
    bool add(const std::string& format,const std::string& id){
        return !format.empty()&&!id.empty()&&candidates.emplace(format,id).second;
    }
    std::size_t size()const{return candidates.size();}
};
struct Counts {
    int discovered=0,probed=0,blocked=0,failed=0,noDescription=0,excludedSelf=0;
    int instruments=0,effects=0,listingFailed=0,registeredAU=0;
};
}
