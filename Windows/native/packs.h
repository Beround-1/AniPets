#pragma once
#include <filesystem>
#include <vector>
#include <set>
#include <fstream>

// AP01: little-endian counts, character records, relative frame table, PNGs, FNV-1a.
struct LocalPet {
    std::string key;
    std::wstring name;
    std::array<Clip,14> actions;
};
struct LocalPack {
    std::vector<BYTE> data;
    std::vector<Frame> frames;
    std::vector<LocalPet> pets;
    int first=0;
};
constexpr int localBase=1000000;
inline std::vector<LocalPack> packs;
inline std::vector<LocalPet> extras;
inline int petCount=int(std::size(petKeys));
inline const char* keyAt(int i){
    return i<int(std::size(petKeys))?petKeys[i]:extras[i-std::size(petKeys)].key.c_str();
}
inline LocalPack readPack(const std::filesystem::path& path,int first){
    LocalPack pack;
    pack.first=first;
    auto size=std::filesystem::file_size(path);
    check(size>=16 && size<=64*1024*1024);
    pack.data.resize(size);
    auto raw=pack.data.data();
    std::ifstream input(path,std::ios::binary);
    check(bool(input.read(reinterpret_cast<char*>(raw),size)));
    size-=4;
    unsigned checksum=2166136261u,stored;
    for(size_t i=0;i<size;++i)checksum=(checksum^raw[i])*16777619u;
    memcpy(&stored,raw+size,4);
    check(checksum==stored && !memcmp(raw,"AP01",4));
    int count,frames;
    memcpy(&count,raw+4,4);memcpy(&frames,raw+8,4);
    check(count>0 && count<=120 && frames>0 && frames<=50000);
    static_assert(sizeof(Clip)==12);
    size_t pos=12,table=pos+264*count,end=table+frames*sizeof(Frame);
    check(end<size);
    std::set<std::string> used;
    for(int i=0;i<petCount;++i)used.insert(keyAt(i));
    for(int i=0;i<count;++i,pos+=264){
        LocalPet pet{};
        const char* p=reinterpret_cast<const char*>(raw+pos);
        check(!p[31] && !p[95]);
        pet.key=p;
        check(!pet.key.empty() && used.insert(pet.key).second &&
              pet.key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-")==std::string::npos);
        wchar_t name[64]{};
        check(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,p+32,-1,name,64)>1);
        pet.name=name;
        memcpy(pet.actions.data(),p+96,168);
        for(auto& c:pet.actions){
            check(c.first>=0 && c.dirs>0 && c.dirs<=32 && c.count>0 && c.count<=512 &&
                  c.first<=frames-c.count*c.dirs);
            c.first+=first;
        }
        pack.pets.push_back(pet);
    }
    pack.frames.resize(frames);
    memcpy(pack.frames.data(),raw+table,frames*sizeof(Frame));
    for(auto& f:pack.frames){
        check(f.w>0 && f.h>0 && f.w<=512 && f.h<=512 && f.x>=-512 && f.x<=512 &&
              f.y>=-512 && f.y<=512 && f.length>=33 && f.offset>=0 &&
              size_t(f.offset)>=end && size_t(f.offset)+f.length<=size);
        auto png=raw+f.offset;
        check(!memcmp(png,"\x89PNG\r\n\x1a\n",8) && !memcmp(png+12,"IHDR",4));
        auto dim=[](const BYTE* p){return p[0]==0 && p[1]==0?p[2]*256+p[3]:0;};
        check(dim(png+16)==f.w && dim(png+20)==f.h);
    }
    return pack;
}
inline int loadPacks(const std::filesystem::path& dir){
    namespace fs=std::filesystem;
    std::error_code ec;
    std::vector<fs::path> paths;
    if(fs::exists(dir,ec)){
        for(fs::directory_iterator it(dir,ec),end;!ec && it!=end;it.increment(ec)){
            if(_wcsicmp(it->path().extension().c_str(),L".anipets")==0 && it->is_regular_file(ec))
                paths.push_back(it->path());
            if(ec)break;
        }
    }
    if(ec)return -1;
    std::sort(paths.begin(),paths.end());
    packs.clear();extras.clear();
    petCount=int(std::size(petKeys));
    int first=localBase;
    size_t total=0;
    for(auto& path:paths)try{
        auto pack=readPack(path,first);
        if(total+pack.data.size()>256*1024*1024 || packs.size()>=64)continue;
        total+=pack.data.size();
        first+=int(pack.frames.size());
        extras.insert(extras.end(),pack.pets.begin(),pack.pets.end());
        petCount=int(std::size(petKeys)+extras.size());
        packs.push_back(std::move(pack));
    }catch(const std::exception&){
        OutputDebugStringW((L"AniPets: invalid package "+path.wstring()+L"\n").c_str());
    }
    return int(paths.size()-packs.size());
}
