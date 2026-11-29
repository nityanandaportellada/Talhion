//Modulo de cabecalho responsavel por disponibilizar o servidor HTTP da API do Talhion
#ifndef API_SERVER_H
#define API_SERVER_H

#include <sqlite3.h>
#include <string>

//Inicializa o servidor HTTP utilizado pelo futuro front-end
void iniciarServidorApi(
    sqlite3 *db,
    const std::string &host,
    int porta
);

#endif
