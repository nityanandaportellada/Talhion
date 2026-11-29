#pragma once
#include <sqlite3.h>
#include <filesystem>
#include <chrono>
#include <ctime>
#include <string>
#include <iostream>
inline bool backupLocal(sqlite3* db,const std::filesystem::path& raiz){
 namespace fs=std::filesystem;
 try{
  fs::create_directories(raiz/"backups"); auto t=std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());char dia[16]{};auto tm=std::localtime(&t);if(!tm)return false;std::strftime(dia,sizeof(dia),"%Y-%m-%d",tm);
  auto destino=raiz/"backups"/(std::string("talhion-")+dia+".db");
  auto verificar=[](sqlite3*d){sqlite3_stmt*s=nullptr;bool ok=sqlite3_prepare_v2(d,"PRAGMA integrity_check",-1,&s,nullptr)==SQLITE_OK&&sqlite3_step(s)==SQLITE_ROW&&std::string(reinterpret_cast<const char*>(sqlite3_column_text(s,0)))=="ok";sqlite3_finalize(s);return ok;};
  if(fs::exists(destino)){sqlite3*d=nullptr;bool ok=sqlite3_open_v2(destino.string().c_str(),&d,SQLITE_OPEN_READONLY,nullptr)==SQLITE_OK&&verificar(d);sqlite3_close(d);if(ok)return true;destino=raiz/"backups"/(std::string("talhion-")+dia+"-"+std::to_string(t)+".db");}
  auto tmp=destino;tmp+=".tmp";if(fs::exists(tmp))return false;sqlite3*d=nullptr;
  if(sqlite3_open_v2(tmp.string().c_str(),&d,SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE,nullptr)!=SQLITE_OK){sqlite3_close(d);return false;}
  sqlite3_backup*b=sqlite3_backup_init(d,"main",db,"main");int rc=b?sqlite3_backup_step(b,-1):SQLITE_ERROR;int fim=b?sqlite3_backup_finish(b):SQLITE_ERROR;bool ok=rc==SQLITE_DONE&&fim==SQLITE_OK&&verificar(d);sqlite3_close(d);if(!ok){fs::remove(tmp);return false;}fs::rename(tmp,destino);return true;
 }catch(const std::exception&e){std::cerr<<"Backup: "<<e.what()<<"\n";return false;}
}
