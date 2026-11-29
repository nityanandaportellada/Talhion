//Ponto de entrada responsavel pela inicializacao da API REST do Talhion

#include <iostream>
#include <sqlite3.h>
#include <string>

#include "api_server.h"
#include "api_config.h"
#include "database_migrations.h"
#include "backup_local.h"
#include "coleta_periodica.h"

#ifndef TALHION_PROJECT_DIR
#define TALHION_PROJECT_DIR "."
#endif

int main()
{
    sqlite3 *db = nullptr;
    const std::string caminhoBanco = std::string(TALHION_PROJECT_DIR) + "/talhion.db";

    int resultado = sqlite3_open_v2(
        caminhoBanco.c_str(),
        &db,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX,
        nullptr
    );

    if (resultado != SQLITE_OK) {
        std::cerr << "Nao foi possivel abrir talhion.db.\n";
        if (db) {
            std::cerr << sqlite3_errmsg(db) << "\n";
            sqlite3_close(db);
        }
        return 1;
    }

    if (!backupLocal(db,TALHION_PROJECT_DIR)) {std::cerr<<"Falha ao criar/verificar backup diario. Banco nao migrado.\n";sqlite3_close(db);return 1;}
    if (!aplicarMigracoes(db)) {
        std::cerr << "Nao foi possivel preparar ou migrar o banco de dados.\n";
        sqlite3_close(db);
        return 1;
    }

    std::cout << "\n====================================\n";
    std::cout << "          TALHION API v0.7.1\n";
    std::cout << "====================================\n";
    std::cout << "Endereco: http://" << TALHION_API_HOST << ":" << TALHION_API_PORT << "\n";
    std::cout << "Banco: " << caminhoBanco << "\n";
    std::cout << "Schema: " << obterVersaoSchema(db) << "\n";
    std::cout << "Pressione CTRL+C para encerrar.\n\n";

    { ColetaPeriodica coleta(caminhoBanco); iniciarServidorApi(db, TALHION_API_HOST, TALHION_API_PORT); }
    sqlite3_close(db);
    return 0;
}
