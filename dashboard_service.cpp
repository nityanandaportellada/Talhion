#include "dashboard_service.h"
#include "meteorologia_service.h"
#include "notificacoes_service.h"
#include "risco_service.h"

#include <algorithm>
#include <map>

namespace {

double contar(sqlite3 *db, const std::string &sql)
{
    sqlite3_stmt *stmt = nullptr;
    double valor = 0;

    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK
        && sqlite3_step(stmt) == SQLITE_ROW) {
        valor = sqlite3_column_double(stmt, 0);
    }

    sqlite3_finalize(stmt);
    return valor;
}

std::string classificar(double percentual)
{
    if (percentual < 25.0) return "BAIXO";
    if (percentual < 60.0) return "MEDIO";
    if (percentual < 85.0) return "ALTO";
    return "MUITO ALTO";
}

}

ResultadoOperacao servicoDashboardResumo(sqlite3 *db, DashboardResumoDTO &resumo)
{
    servicoSincronizarNotificacoes(db);

    resumo = {};
    resumo.talhoesTotal=contar(db,"SELECT count(*) FROM talhoes");
    resumo.areaTotal=contar(db,"SELECT COALESCE(sum(area),0) FROM talhoes");
    resumo.areaCultivada=contar(db,"SELECT COALESCE(sum(area),0) FROM producoes WHERE status='EM_ANDAMENTO'");
    resumo.producoesAtivas = contar(db, "SELECT COUNT(*) FROM producoes WHERE status='EM_ANDAMENTO';");
    resumo.alertasPragas = contar(db, "SELECT COUNT(*) FROM alertas_persistidos WHERE tipo='PRAGA' AND lido=0 AND expirado=0 AND estado<>'RESOLVIDO';");
    resumo.alertasClima = contar(db, "SELECT COUNT(*) FROM alertas_persistidos WHERE tipo='CLIMA' AND lido=0 AND expirado=0 AND estado<>'RESOLVIDO';");
    resumo.alertasRisco = contar(db, "SELECT COUNT(*) FROM alertas_persistidos WHERE tipo='RISCO' AND lido=0 AND expirado=0 AND estado<>'RESOLVIDO';");
    resumo.alertasNaoLidos = contar(db, "SELECT COUNT(*) FROM alertas_persistidos WHERE lido=0 AND expirado=0 AND estado<>'RESOLVIDO';");

    PrevisaoMeteorologicaDTO previsao;
    ResultadoOperacao rp = servicoObterPrevisaoMeteorologica(db, previsao);
    if (rp.sucesso) {
        resumo.possuiClima = true;
        resumo.temperaturaAtual = previsao.temperaturaAtual;
        resumo.umidadeAtual = previsao.umidadeAtual;
    }

    std::vector<RiscoTalhaoDTO> riscos;
    ResultadoOperacao rr = servicoListarRiscos(db, riscos);

    if (rr.sucesso && !riscos.empty()) {
        //O indicador consolidado usa o maior risco disponivel.
        bool tem=false;
        for(const auto &r:riscos) {if(!r.disponivel){++resumo.talhoesSemRisco;continue;} tem=true; if(r.percentual>=60)++resumo.talhoesRiscoAlto; resumo.riscoPercentual=std::max(resumo.riscoPercentual,r.percentual);}
        if(tem) resumo.riscoClassificacao=classificar(resumo.riscoPercentual);
    }

    //O dashboard permanece acessivel mesmo quando a localizacao ainda nao foi configurada.
    return {true, "Resumo do dashboard consultado com sucesso."};
}

ResultadoOperacao servicoDashboardEvolucaoRisco(sqlite3 *db, std::vector<PontoRiscoDTO> &pontos)
{
    pontos.clear();

    std::vector<RiscoTalhaoDTO> riscos;
    ResultadoOperacao resultado = servicoListarRiscos(db, riscos);
    if (!resultado.sucesso) return resultado;

    if (riscos.empty()) return {true, "Nao existem talhoes para calcular a previsao de risco."};

    //Usa exatamente os mesmos calculos diarios retornados pelo modulo de risco, evitando divergencia entre telas.
    std::map<std::string, std::pair<double, int>> acumulado;

    for (const auto &risco : riscos) {
        for (const auto &dia : risco.previsao5Dias) {
            auto &item = acumulado[dia.data];
            item.first = std::max(item.first,dia.percentual);
            item.second += 1;
        }
    }

    for (const auto &[data, valores] : acumulado) {
        if (valores.second <= 0) continue;
        PontoRiscoDTO ponto;
        ponto.data = data;
        ponto.percentual = valores.first;
        pontos.push_back(ponto);
    }

    return {true, "Previsao consolidada de risco dos proximos cinco dias consultada com sucesso."};
}
