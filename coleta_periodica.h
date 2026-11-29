#pragma once
#include <sqlite3.h>
#include <thread>
#include <chrono>
#include <mutex>
#include <condition_variable>
#include <iostream>
#include "talhoes_service.h"
#include "meteorologia_service.h"
#include "notificacoes_service.h"
// Runs in the local API process; a dedicated SQLite connection avoids sharing a transaction with HTTP handlers.
class ColetaPeriodica {
 std::mutex mutex_;std::condition_variable cv_;bool parar_=false;std::thread worker_;
public:
 explicit ColetaPeriodica(std::string caminho):worker_([this,caminho]{
   sqlite3*db=nullptr;if(sqlite3_open_v2(caminho.c_str(),&db,SQLITE_OPEN_READWRITE|SQLITE_OPEN_FULLMUTEX,nullptr)!=SQLITE_OK){sqlite3_close(db);return;}
   sqlite3_busy_timeout(db,5000);sqlite3_exec(db,"PRAGMA foreign_keys=ON",nullptr,nullptr,nullptr);
   for(;;){
    {std::lock_guard<std::mutex> lock(mutex_);if(parar_)break;}
    try{std::vector<TalhaoDTO> ts;if(servicoListarTalhoes(db,ts).sucesso)for(const auto&t:ts){ {std::lock_guard<std::mutex> lock(mutex_);if(parar_)break;}if(t.latitude&&t.longitude){PrevisaoMeteorologicaDTO p;servicoObterPrevisaoTalhao(db,t.codigo,p);}}servicoSincronizarNotificacoes(db);}catch(const std::exception&e){std::cerr<<"Coleta meteorologica: "<<e.what()<<"\n";}
    std::unique_lock<std::mutex> lock(mutex_);if(cv_.wait_for(lock,std::chrono::minutes(15),[this]{return parar_;}))break;
   }sqlite3_close(db);
 }){}
 ~ColetaPeriodica(){{std::lock_guard<std::mutex>lock(mutex_);parar_=true;}cv_.notify_all();if(worker_.joinable())worker_.join();}
 ColetaPeriodica(const ColetaPeriodica&)=delete;ColetaPeriodica&operator=(const ColetaPeriodica&)=delete;
};
