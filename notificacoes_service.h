#ifndef NOTIFICACOES_SERVICE_H
#define NOTIFICACOES_SERVICE_H

#include <sqlite3.h>
#include <vector>
#include "modelos.h"
#include "resultado.h"

ResultadoOperacao servicoSincronizarNotificacoes(sqlite3 *db);
ResultadoOperacao servicoListarNotificacoes(sqlite3 *db, std::vector<NotificacaoDTO> &alertas, bool somenteNaoLidos=false);
ResultadoOperacao servicoMarcarNotificacaoLida(sqlite3 *db, int id);
ResultadoOperacao servicoAlterarEstadoNotificacao(sqlite3 *db,int id,const std::string &estado);
ResultadoOperacao servicoMarcarTodasNotificacoesLidas(sqlite3 *db);

#endif
