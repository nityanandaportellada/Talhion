#include <stdio.h>
#include <sqlite3.h>
#include "banco.h"
#include "database_migrations.h"

//Modulo que prepara, cria e atualiza o banco de dados

//Inicializa o banco e aplica as migracoes necessarias sem apagar os dados existentes
int inicializarBanco(sqlite3 *db)
{
    if (!aplicarMigracoes(db)) {
        printf("Erro ao inicializar ou atualizar o banco de dados.\n");
        return 0;
    }

    printf("Banco de dados inicializado com sucesso.\n");
    return 1;
}
