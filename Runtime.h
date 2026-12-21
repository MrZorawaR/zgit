#include "FileHasher.h"
#pragma once
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <vector>
#include <set>
#include <iostream>
#include <algorithm>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
namespace runtime {
namespace fs=std::filesystem;
using namespace std;
inline void require(bool ok,string error){
    if(!ok) throw runtime_error(error);
}
inline string quoteJson(string s){
    if(!s.empty() && !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0)){
        wstring w(s.size(),0);
        int n=MultiByteToWideChar(CP_ACP,0,s.data(),int(s.size()),w.data(),int(w.size()));
        s.resize(w.size()*4);
        s.resize(WideCharToMultiByte(CP_UTF8,0,w.data(),n,s.data(),int(s.size()),nullptr,nullptr));
    }
    string r="\"";
    for(unsigned char c:s){
        if(c<32){
            char b[7]; snprintf(b,sizeof b,"\\u%04x",c); r+=b;
        }else{
            if(c=='"'||c=='\\') r+='\\';
            r+=char(c);
        }
    }
    return r+'"';
}
inline vector<string> rows;
inline string fields;
inline void row(string key,string value,string extra=""){
    rows.push_back("{"+quoteJson(key)+":"+quoteJson(value)+extra+"}");
}
inline string commitFields(int id,string message,string author,string time){
    return ",\"commit_id\":"+to_string(id)+",\"message\":"+quoteJson(message)+
        ",\"author\":"+quoteJson(author)+",\"timestamp\":"+quoteJson(time);
}
inline int number(string s){
    require(!s.empty() && s.size()<10 && s[0]!='0' && s.find_first_not_of("0123456789")==string::npos,"Invalid commit ID: "+s);
    return stoi(s);
}
struct Lock {
    HANDLE h;
    explicit Lock(fs::path dir){
        h=CreateFileW((dir/"operation.lock").c_str(),GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,
                      FILE_FLAG_DELETE_ON_CLOSE,nullptr);
        require(h!=INVALID_HANDLE_VALUE,"Repository busy or lock unavailable.");
    }
    ~Lock(){CloseHandle(h);}
};
inline void publish(fs::path tmp,fs::path dest,bool replace=true){
    require(MoveFileExW(tmp.c_str(),dest.c_str(),MOVEFILE_WRITE_THROUGH|(replace?MOVEFILE_REPLACE_EXISTING:0)),
            "Cannot publish "+dest.string());
}
inline void writeText(fs::path dest,string data){
    fs::path tmp=dest; tmp+=".new";
    ofstream out(tmp);
    out<<data;
    out.close();
    require(bool(out),"Cannot write "+tmp.string());
    publish(tmp,dest);
}
inline bool hashValid(string h){
    return h.size()==64 && h.find_first_not_of("0123456789abcdef")==string::npos;
}
inline void safePath(fs::path root,fs::path p){
    auto rel=p.lexically_relative(root);
    require(p.is_absolute() && !rel.empty() && !rel.is_absolute() && p==p.lexically_normal(),"Invalid repository path "+p.string());
    for(auto part:rel){
        auto name=part.string();
        require(!name.empty() && name.back()!='.' && name.back()!=' ' && name.find(':')==string::npos &&
                _stricmp(name.c_str(),".ivcs")!=0,"Unsafe repository path "+p.string());
        root/=part;
        auto attrs=GetFileAttributesW(root.c_str());
        require(attrs==INVALID_FILE_ATTRIBUTES || !(attrs&FILE_ATTRIBUTE_REPARSE_POINT),"Linked path "+root.string());
    }
}
inline fs::path meta(fs::path d,int id){return d/"commits"/("commit_"+to_string(id)+".meta");}
inline fs::path snap(fs::path d,int id){return d/"snapshots"/("snapshot_"+to_string(id)+".meta");}
inline fs::path snapshot(fs::path d,int id){
    auto legacy=meta(d,id).replace_extension(".snapshot");
    if(!fs::exists(legacy)) return snap(d,id);
    require(!fs::exists(snap(d,id)),"Duplicate snapshot "+to_string(id));
    return legacy;
}
inline int history(fs::path d){
    set<int> ids;
    for(auto folder:{"commits","snapshots"}){
        auto dir=d/folder;
        if(!fs::exists(dir)) continue;
        for(auto &e:fs::directory_iterator(dir)){
            auto p=e.path();
            if(p.extension()==".new") continue;
            string prefix=dir.filename()=="commits"?"commit_":"snapshot_";
            require(e.is_regular_file() && p.stem().string().find(prefix)==0,"Unexpected entry "+p.string());
            int id=number(p.stem().string().substr(prefix.size()));
            require(p==meta(d,id)||p==snapshot(d,id),"Invalid entry "+p.string());
            ids.insert(id);
        }
    }
    int last=0;
    for(int id:ids){
        require(id==++last && fs::is_regular_file(snapshot(d,id)),"Missing snapshot or history gap near "+to_string(id));
        ifstream in(meta(d,id));
        string a,b,c,t,extra;
        require(getline(in,a)&&getline(in,b)&&getline(in,c)&&getline(in,t)&&a==to_string(id)&&
                !b.empty()&&!c.empty()&&t.size()==19,"Invalid metadata for commit "+to_string(id));
        if(getline(in,extra)){
            require(hashValid(extra) && !in.bad(),"Invalid snapshot checksum");
            string trailing;
            require(!getline(in,trailing),"Unexpected commit metadata");
        }else{
            require(snapshot(d,id)!=snap(d,id),"Missing snapshot checksum");
        }
    }
    return last;
}
}
