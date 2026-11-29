#ifndef CONFIGURACOES_SERVICE_H
#define CONFIGURACOES_SERVICE_H

#include <sqlite3.h>
#include "modelos.h"
#include "resultado.h"

ResultadoOperacao servicoObterConfiguracoes(sqlite3 *db, ConfiguracaoDTO &configuracao);
ResultadoOperacao servicoSalvarConfiguracoes(sqlite3 *db, const ConfiguracaoDTO &configuracao);

#endif
