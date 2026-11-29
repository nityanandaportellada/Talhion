//Modulo de cabecalho responsavel pelas migracoes do banco de dados do Talhion
#ifndef DATABASE_MIGRATIONS_H
#define DATABASE_MIGRATIONS_H

#include <sqlite3.h>

bool aplicarMigracoes(sqlite3 *db);
int obterVersaoSchema(sqlite3 *db);

#endif
