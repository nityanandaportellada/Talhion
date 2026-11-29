//Modulo responsavel pelo calculo de risco dos talhoes usando a previsao meteorologica dia a dia dos proximos cinco dias

#include "risco_service.h"
#include "clima.h"
#include "configuracoes_service.h"
#include "meteorologia_service.h"
#include "talhoes_service.h"

#include <algorithm>

namespace {

std::string classificarPercentual(double percentual)
{
    if (percentual < 25.0) return "BAIXO";
    if (percentual < 60.0) return "MEDIO";
    if (percentual < 85.0) return "ALTO";
    return "MUITO ALTO";
}

double normalizarNivel(double nivel)
{
    return std::clamp(((nivel - 1.0) / 3.0) * 100.0, 0.0, 100.0);
}

int riscoPragaMaisRecente(sqlite3 *db, int codigoTalhao)
{
    sqlite3_stmt *stmt = nullptr;
    int risco = 1;

    const char *sql =
        "SELECT MAX(p.nivel_risco) "
        "FROM ocorrencias_pragas o "
        "INNER JOIN pragas p ON o.codigo_praga=p.codigo "
        "WHERE o.codigo_talhao=? "
        "AND o.data=("
            "SELECT o2.data FROM ocorrencias_pragas o2 "
            "WHERE o2.codigo_talhao=? "
            "ORDER BY o2.data DESC "
            "LIMIT 1"
        ");";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return risco;

    sqlite3_bind_int(stmt, 1, codigoTalhao);
    sqlite3_bind_int(stmt, 2, codigoTalhao);

    if (sqlite3_step(stmt) == SQLITE_ROW && sqlite3_column_type(stmt, 0) != SQLITE_NULL) {
        risco = sqlite3_column_int(stmt, 0);
    }

    sqlite3_finalize(stmt);
    return std::clamp(risco, 1, 4);
}

double mediaHistoricaInfestacao(sqlite3 *db, int codigoTalhao)
{
    sqlite3_stmt *stmt = nullptr;
    double media = 1.0;

    if (sqlite3_prepare_v2(
            db,
            "SELECT AVG(nivel_infestacao) FROM ocorrencias_pragas WHERE codigo_talhao=?;",
            -1,
            &stmt,
            nullptr
        ) == SQLITE_OK) {
        sqlite3_bind_int(stmt, 1, codigoTalhao);
        if (sqlite3_step(stmt) == SQLITE_ROW && sqlite3_column_type(stmt, 0) != SQLITE_NULL) {
            media = sqlite3_column_double(stmt, 0);
        }
    }

    sqlite3_finalize(stmt);
    return std::clamp(media, 1.0, 4.0);
}

RiscoDiaPrevistoDTO calcularRiscoDia(
    const PrevisaoDiaDTO &dia,
    int riscoPraga,
    double historicoNivel,
    const ConfiguracaoDTO &config
)
{
    RiscoDiaPrevistoDTO resultado;
    resultado.data = dia.data;
    resultado.temperaturaMaxima = dia.temperaturaMaxima;
    resultado.temperaturaMinima = dia.temperaturaMinima;
    resultado.umidadeMaxima = dia.umidadeMaxima;
    resultado.umidadeMinima = dia.umidadeMinima;
    resultado.probabilidadePrecipitacao = dia.probabilidadePrecipitacao;

    resultado.riscoTemperatura = std::max(
        calcularRiscoTemperatura(static_cast<float>(dia.temperaturaMaxima)),
        calcularRiscoTemperatura(static_cast<float>(dia.temperaturaMinima))
    );

    resultado.riscoUmidade = std::max(
        calcularRiscoUmidade(static_cast<float>(dia.umidadeMaxima)),
        calcularRiscoUmidade(static_cast<float>(dia.umidadeMinima))
    );

    resultado.riscoPraga = riscoPraga;
    resultado.riscoFinal = resultado.riscoTemperatura * resultado.riscoUmidade * resultado.riscoPraga;

    const double componentePragas = normalizarNivel(riscoPraga);
    const double componenteClima = (
        normalizarNivel(resultado.riscoTemperatura)
        + normalizarNivel(resultado.riscoUmidade)
    ) / 2.0;
    const double componenteHistorico = normalizarNivel(historicoNivel);

    resultado.percentual = std::clamp(
        componentePragas * config.pesoPragas
        + componenteClima * config.pesoClima
        + componenteHistorico * config.pesoHistorico,
        0.0,
        100.0
    );

    resultado.classificacao = classificarPercentual(resultado.percentual);
    return resultado;
}

}

ResultadoOperacao servicoCalcularRiscoTalhao(sqlite3 *db, int codigoTalhao, RiscoTalhaoDTO &risco)
{
    TalhaoDTO talhao;
    ResultadoOperacao busca = servicoBuscarTalhao(db, codigoTalhao, talhao);
    if (!busca.sucesso) return busca;

    risco = {}; risco.codigoTalhao=talhao.codigo; risco.nomeTalhao=talhao.nome;
    sqlite3_stmt *obs=nullptr; bool tem=false;
    if(sqlite3_prepare_v2(db,"SELECT 1 FROM ocorrencias_pragas WHERE codigo_talhao=? LIMIT 1",-1,&obs,nullptr)==SQLITE_OK){sqlite3_bind_int(obs,1,codigoTalhao);tem=sqlite3_step(obs)==SQLITE_ROW;} sqlite3_finalize(obs);
    PrevisaoMeteorologicaDTO previsao;
    ResultadoOperacao rp = servicoObterPrevisaoTalhao(db, codigoTalhao, previsao);
    if (!rp.sucesso) {risco.motivo=rp.mensagem; risco.classificacao="INDISPONIVEL"; return {true,rp.mensagem};}

    ConfiguracaoDTO config;
    ResultadoOperacao rc = servicoObterConfiguracoes(db, config);
    if (!rc.sucesso) return rc;

    const bool possuiOcorrencias = tem;
    const int riscoPraga = possuiOcorrencias ? riscoPragaMaisRecente(db, codigoTalhao) : 1;
    const double historicoNivel = possuiOcorrencias ? mediaHistoricaInfestacao(db, codigoTalhao) : 1.0;

    risco = {};
    risco.codigoTalhao = talhao.codigo;
    risco.nomeTalhao = talhao.nome;
    risco.riscoPraga = riscoPraga;

    for (const auto &dia : previsao.dias) {
        risco.previsao5Dias.push_back(
            calcularRiscoDia(dia, riscoPraga, historicoNivel, config)
        );
    }

    if (risco.previsao5Dias.empty()) {
        return {false, "A previsao meteorologica nao retornou dias suficientes para calcular o risco."};
    }

    //O risco consolidado representa o pior dia previsto dentro da janela de cinco dias.
    const auto pior = std::max_element(
        risco.previsao5Dias.begin(),
        risco.previsao5Dias.end(),
        [](const RiscoDiaPrevistoDTO &a, const RiscoDiaPrevistoDTO &b) {
            return a.percentual < b.percentual;
        }
    );

    risco.riscoTemperatura = pior->riscoTemperatura;
    risco.riscoUmidade = pior->riscoUmidade;
    risco.riscoPraga = pior->riscoPraga;
    risco.riscoFinal = pior->riscoFinal;
    risco.percentual = pior->percentual;
    risco.classificacao = pior->classificacao;
    risco.disponivel=true;
    if (!possuiOcorrencias) {
        risco.motivo = "Sem ocorrencias registradas; indice estimado com base no clima e na linha de base fitossanitaria.";
    }
    sqlite3_stmt *hist=nullptr;
    if(sqlite3_prepare_v2(db,"INSERT OR IGNORE INTO risco_historico(codigo_talhao,emitido_em,data,percentual,modelo) VALUES(?,?,?,?, 'HEURISTICO_V1')",-1,&hist,nullptr)==SQLITE_OK){
      for(const auto &dia:risco.previsao5Dias){sqlite3_bind_int(hist,1,codigoTalhao);sqlite3_bind_text(hist,2,previsao.atualizadoEm.c_str(),-1,SQLITE_TRANSIENT);sqlite3_bind_text(hist,3,dia.data.c_str(),-1,SQLITE_TRANSIENT);sqlite3_bind_double(hist,4,dia.percentual);sqlite3_step(hist);sqlite3_reset(hist);}
    } sqlite3_finalize(hist);

    return {true, "Risco previsto calculado dia a dia com o clima dos proximos cinco dias."};
}

ResultadoOperacao servicoListarRiscos(sqlite3 *db, std::vector<RiscoTalhaoDTO> &riscos)
{
    riscos.clear();

    std::vector<TalhaoDTO> talhoes;
    ResultadoOperacao rt = servicoListarTalhoes(db, talhoes);
    if (!rt.sucesso) return rt;

    for (const TalhaoDTO &talhao : talhoes) {
        RiscoTalhaoDTO risco;
        ResultadoOperacao r = servicoCalcularRiscoTalhao(db, talhao.codigo, risco);
        if (!r.sucesso) {risco.codigoTalhao=talhao.codigo;risco.nomeTalhao=talhao.nome;risco.classificacao="INDISPONIVEL";risco.motivo=r.mensagem;}
        riscos.push_back(risco);
    }

    return {true, "Riscos previstos dos proximos cinco dias consultados com sucesso."};
}
