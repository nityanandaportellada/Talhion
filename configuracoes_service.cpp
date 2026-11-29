#include "configuracoes_service.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace {

bool unidadeValida(const std::string &unidade)
{
    static const std::vector<std::string> unidades = {
        "Hectares (ha)",
        "Metros quadrados (m²)",
        "Quilômetros quadrados (km²)",
        "Acres (ac)",
        "Alqueire paulista",
        "Alqueire mineiro/goiano"
    };

    return std::find(unidades.begin(), unidades.end(), unidade) != unidades.end();
}

}

ResultadoOperacao servicoObterConfiguracoes(sqlite3 *db, ConfiguracaoDTO &c)
{
    sqlite3_stmt *stmt = nullptr;
    const char *sql =
        "SELECT nome_propriedade,unidade_area,idioma,alerta_pragas,alerta_clima,alerta_risco,"
        "relatorios_automaticos,latitude,longitude,peso_pragas,peso_clima,peso_historico,localizacao_configurada "
        "FROM configuracoes WHERE id=1;";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return {false, sqlite3_errmsg(db)};
    if (sqlite3_step(stmt) != SQLITE_ROW) { sqlite3_finalize(stmt); return {false, "Configuracoes nao encontradas."}; }

    c.nomePropriedade = reinterpret_cast<const char *>(sqlite3_column_text(stmt,0));
    c.unidadeArea = reinterpret_cast<const char *>(sqlite3_column_text(stmt,1));
    c.idioma = reinterpret_cast<const char *>(sqlite3_column_text(stmt,2));
    c.alertaPragas = sqlite3_column_int(stmt,3) != 0;
    c.alertaClima = sqlite3_column_int(stmt,4) != 0;
    c.alertaRisco = sqlite3_column_int(stmt,5) != 0;
    c.relatoriosAutomaticos = sqlite3_column_int(stmt,6) != 0;
    c.latitude = sqlite3_column_double(stmt,7);
    c.longitude = sqlite3_column_double(stmt,8);
    c.pesoPragas = sqlite3_column_double(stmt,9);
    c.pesoClima = sqlite3_column_double(stmt,10);
    c.pesoHistorico = sqlite3_column_double(stmt,11);
    c.localizacaoConfigurada = sqlite3_column_int(stmt,12) != 0;

    sqlite3_finalize(stmt);
    return {true, "Configuracoes consultadas com sucesso."};
}

ResultadoOperacao servicoSalvarConfiguracoes(sqlite3 *db, const ConfiguracaoDTO &c)
{
    if (c.nomePropriedade.empty() || c.unidadeArea.empty() || c.idioma.empty()) {
        return {false, "Nome da propriedade, unidade e idioma sao obrigatorios."};
    }

    if (!unidadeValida(c.unidadeArea)) {
        return {false, "Unidade de area nao suportada."};
    }

    if (c.latitude < -90.0 || c.latitude > 90.0) {
        return {false, "Latitude deve estar entre -90 e 90."};
    }

    if (c.longitude < -180.0 || c.longitude > 180.0) {
        return {false, "Longitude deve estar entre -180 e 180."};
    }

    double soma = c.pesoPragas + c.pesoClima + c.pesoHistorico;
    if (std::fabs(soma - 1.0) > 0.0001) {
        return {false, "A soma dos pesos de risco deve ser 1.00."};
    }

    sqlite3_stmt *stmt = nullptr;
    const char *sql =
        "UPDATE configuracoes SET nome_propriedade=?,unidade_area=?,idioma=?,alerta_pragas=?,alerta_clima=?,"
        "alerta_risco=?,relatorios_automaticos=?,latitude=?,longitude=?,peso_pragas=?,peso_clima=?,peso_historico=?,"
        "localizacao_configurada=1 WHERE id=1;";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return {false, sqlite3_errmsg(db)};

    sqlite3_bind_text(stmt,1,c.nomePropriedade.c_str(),-1,SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt,2,c.unidadeArea.c_str(),-1,SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt,3,c.idioma.c_str(),-1,SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt,4,c.alertaPragas?1:0);
    sqlite3_bind_int(stmt,5,c.alertaClima?1:0);
    sqlite3_bind_int(stmt,6,c.alertaRisco?1:0);
    sqlite3_bind_int(stmt,7,c.relatoriosAutomaticos?1:0);
    sqlite3_bind_double(stmt,8,c.latitude);
    sqlite3_bind_double(stmt,9,c.longitude);
    sqlite3_bind_double(stmt,10,c.pesoPragas);
    sqlite3_bind_double(stmt,11,c.pesoClima);
    sqlite3_bind_double(stmt,12,c.pesoHistorico);

    bool sucesso = sqlite3_step(stmt) == SQLITE_DONE;
    std::string mensagem = sucesso ? "Configuracoes salvas com sucesso. A previsao meteorologica passara a usar esta localizacao." : sqlite3_errmsg(db);
    sqlite3_finalize(stmt);
    return {sucesso, mensagem};
}
