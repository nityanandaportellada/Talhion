#ifndef DASHBOARD_SERVICE_H
#define DASHBOARD_SERVICE_H

#include <sqlite3.h>
#include <vector>
#include "modelos.h"
#include "resultado.h"

ResultadoOperacao servicoDashboardResumo(sqlite3 *db, DashboardResumoDTO &resumo);
ResultadoOperacao servicoDashboardEvolucaoRisco(sqlite3 *db, std::vector<PontoRiscoDTO> &pontos);

#endif
