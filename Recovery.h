#pragma once
#include "Runtime.h"
#include "CommitStorage.h"
#include "FileHasher.h"
#include "BlobStorage.h"
#include <map>
namespace runtime {
inline bool interrupted(fs::path d){
    return fs::exists(d/"commit.pending") || fs::exists(d/"restore.pending") ||
           fs::exists(d/"restore_backup") || fs::exists(d/"restore_temp");
}
inline void recover(fs::path d){
    require(interrupted(d),"No recovery pending");
    cout<<"Recover interrupted operation? (y/n): ";
    string answer;
    getline(cin,answer);
    require(answer=="y"||answer=="Y","Recovery cancelled");
    auto pending=d/"commit.pending";
    if(fs::exists(pending)){
        ifstream in(pending);
        string token;
        in>>token;
        int id=number(token);
        in.close();
        if(fs::exists(meta(d,id))){
            Snapshot committed;
            require(history(d)==id && CommitStorage::LoadCommitSnapshot(d.string(),id,committed),"Incomplete published commit");
            writeText(d/"index.txt","");
        }else if(fs::exists(snap(d,id))){
            // Preserve unpublished data outside the history namespace.
            publish(snap(d,id),d/"unpublished.snapshot");
        }
        fs::remove(pending);
    }
    auto marker=d/"restore.pending";
    if(!fs::exists(marker)){
        require(!interrupted(d),"Unmarked restore backup retained. Inspect manually.");
        return;
    }
    ifstream in(marker);
    int base=0,target=0;
    require(bool(in>>base>>target) && base>0 && base<1000000000 && target>0 && target<=base,"Invalid restore journal");
    in.close();
    int head=history(d);
    require(head==base||head==base+1,"History changed during restore");
    Snapshot before,after;
    require(CommitStorage::LoadCommitSnapshot(d.string(),base,before)&&
            CommitStorage::LoadCommitSnapshot(d.string(),target,after),"Cannot validate recovery snapshots");
    map<string,string> oldFiles,newFiles;
    set<string> paths;
    for(auto &f:before.files){oldFiles[f.path]=f.hash; paths.insert(f.path);}
    for(auto &f:after.files){newFiles[f.path]=f.hash; paths.insert(f.path);}
    if(head==base){
        for(auto &p:paths){
            if(!fs::exists(p)) continue;
            string h=FileHasher::SHA256(p);
            require(!h.empty() && (h==oldFiles[p]||h==newFiles[p]),"Unexpected edits, backup retained: "+p);
        }
        for(auto &p:paths){
            if(oldFiles[p].empty()){
                if(fs::exists(p)) fs::remove(p);
            }else{
                auto tmp=d/"recovery.new";
                require(BlobStorage::RestoreFile(d.string(),oldFiles[p],tmp.string()) &&
                        FileHasher::SHA256(tmp.string())==oldFiles[p],"Recovery failed");
                fs::create_directories(fs::path(p).parent_path());
                publish(tmp,p);
            }
        }
    }else{
        for(auto &p:paths)
            require(newFiles[p].empty()?!fs::exists(p):fs::is_regular_file(p)&&FileHasher::SHA256(p)==newFiles[p],
                    "Restored files changed, backup retained");
    }
    fs::remove_all(d/"restore_temp");
    fs::remove_all(d/"restore_backup");
    fs::remove(marker);
}
inline void check(fs::path d,int count){
    for(int id=1;id<=count;++id){
        Snapshot s;
        require(CommitStorage::LoadCommitSnapshot(d.string(),id,s),"Invalid commit "+to_string(id));
    }
    int objects=0;
    if(fs::exists(d/"objects"))
        for(auto &e:fs::recursive_directory_iterator(d/"objects")){
            if(e.is_directory()||e.path().extension()==".new") continue;
            auto p=e.path();
            auto prefix=p.parent_path().filename().string();
            auto hash=prefix+p.filename().string();
            require(p.parent_path().parent_path()==d/"objects" && prefix.size()==2 && hashValid(hash) &&
                    FileHasher::SHA256(p.string())==hash,"Invalid object "+p.string());
            ++objects;
        }
    fields=",\"commits\":"+to_string(count)+",\"objects\":"+to_string(objects);
    cout<<"Integrity OK: "<<count<<" commits, "<<objects<<" objects\n";
}
}
