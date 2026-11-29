//Modulo de cabecalho responsavel pelo gerenciamento das producoes agricolas
#ifndef PRODUCOES_SERVICE_H
#define PRODUCOES_SERVICE_H

#include <sqlite3.h>
#include <vector>

#include "modelos.h"
#include "resultado.h"

ResultadoOperacao servicoListarProducoes(sqlite3 *db, std::vector<ProducaoDTO> &producoes);
ResultadoOperacao servicoBuscarProducao(sqlite3 *db, int id, ProducaoDTO &producao);
ResultadoOperacao servicoListarProducoesPorTalhao(sqlite3 *db, int codigoTalhao, std::vector<ProducaoDTO> &producoes);
ResultadoOperacao servicoCadastrarProducao(sqlite3 *db, const ProducaoDTO &producao);
ResultadoOperacao servicoEditarProducao(sqlite3 *db, const ProducaoDTO &producao);
ResultadoOperacao servicoExcluirProducao(sqlite3 *db, int id);

#endif
