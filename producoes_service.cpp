//Modulo responsavel pelas regras de negocio e persistencia das producoes agricolas

#include "producoes_service.h"
#include "talhoes_service.h"
#include "datas_agricolas.h"
#include <cmath>

namespace {

bool statusValido(const std::string &status)
{
    return status == "PLANEJADA" || status == "EM_ANDAMENTO" || status == "CONCLUIDA" || status == "CANCELADA";
}

ResultadoOperacao validar(sqlite3 *db, const ProducaoDTO &producao)
{
    TalhaoDTO talhao;
    if (!servicoBuscarTalhao(db, producao.codigoTalhao, talhao).sucesso) {
        return {false, "O talhao informado nao existe."};
    }

    if (producao.cultura.empty()) return {false, "A cultura e obrigatoria."};
    if (!std::isfinite(producao.area) || producao.area <= 0) return {false, "A area deve ser maior que zero."};
    if (producao.area > talhao.area) return {false, "A area da producao nao pode ultrapassar a area do talhao."};
    if (producao.dataPlantio.empty()) {
        ProducaoDTO anterior;
        if (producao.id <= 0 || !servicoBuscarProducao(db, producao.id, anterior).sucesso || !anterior.dataPlantio.empty())
            return {false, "A data de plantio e obrigatoria."};
    }
    for(const auto &d : {producao.dataPlantio,producao.dataColheitaPrevista,producao.dataColheitaReal}) if(!d.empty() && dataIso(d).empty()) return {false,"Data invalida."};
    if(!producao.dataPlantio.empty() && ((!producao.dataColheitaPrevista.empty() && dataIso(producao.dataColheitaPrevista)<dataIso(producao.dataPlantio)) || (!producao.dataColheitaReal.empty() && dataIso(producao.dataColheitaReal)<dataIso(producao.dataPlantio)))) return {false,"Colheita anterior ao plantio."};
    if (!statusValido(producao.status)) return {false, "Status de producao invalido."};
    return {true, "Dados validos."};
}

ProducaoDTO ler(sqlite3_stmt *stmt)
{
    ProducaoDTO p;
    p.id = sqlite3_column_int(stmt, 0);
    p.codigoTalhao = sqlite3_column_int(stmt, 1);
    const unsigned char *nomeTalhao = sqlite3_column_text(stmt, 2);
    const unsigned char *cultura = sqlite3_column_text(stmt, 3);
    p.nomeTalhao = nomeTalhao ? reinterpret_cast<const char *>(nomeTalhao) : "";
    p.cultura = cultura ? reinterpret_cast<const char *>(cultura) : "";
    p.area = sqlite3_column_double(stmt, 4);
    const unsigned char *plantio = sqlite3_column_text(stmt, 5);
    const unsigned char *prevista = sqlite3_column_text(stmt, 6);
    const unsigned char *real = sqlite3_column_text(stmt, 7);
    const unsigned char *status = sqlite3_column_text(stmt, 8);
    const unsigned char *obs = sqlite3_column_text(stmt, 9);
    const unsigned char *criado = sqlite3_column_text(stmt, 10);
    p.dataPlantio = plantio ? reinterpret_cast<const char *>(plantio) : "";
    p.dataColheitaPrevista = prevista ? reinterpret_cast<const char *>(prevista) : "";
    p.dataColheitaReal = real ? reinterpret_cast<const char *>(real) : "";
    p.status = status ? reinterpret_cast<const char *>(status) : "";
    p.observacao = obs ? reinterpret_cast<const char *>(obs) : "";
    p.criadoEm = criado ? reinterpret_cast<const char *>(criado) : "";
    return p;
}

const char *selectBase =
    "SELECT p.id,p.codigo_talhao,t.nome,p.cultura,p.area,p.data_plantio,p.data_colheita_prevista,p.data_colheita_real,p.status,p.observacao,p.criado_em "
    "FROM producoes p INNER JOIN talhoes t ON t.codigo=p.codigo_talhao ";

}

ResultadoOperacao servicoListarProducoes(sqlite3 *db, std::vector<ProducaoDTO> &producoes)
{
    producoes.clear();
    sqlite3_stmt *stmt = nullptr;
    std::string sql = std::string(selectBase) + "ORDER BY p.id DESC;";

    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) return {false, sqlite3_errmsg(db)};
    while (sqlite3_step(stmt) == SQLITE_ROW) producoes.push_back(ler(stmt));
    sqlite3_finalize(stmt);
    return {true, "Producoes consultadas com sucesso."};
}

ResultadoOperacao servicoBuscarProducao(sqlite3 *db, int id, ProducaoDTO &producao)
{
    sqlite3_stmt *stmt = nullptr;
    std::string sql = std::string(selectBase) + "WHERE p.id=?;";
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) return {false, sqlite3_errmsg(db)};
    sqlite3_bind_int(stmt, 1, id);
    if (sqlite3_step(stmt) != SQLITE_ROW) { sqlite3_finalize(stmt); return {false, "Producao nao encontrada."}; }
    producao = ler(stmt);
    sqlite3_finalize(stmt);
    return {true, "Producao encontrada."};
}

ResultadoOperacao servicoListarProducoesPorTalhao(sqlite3 *db, int codigoTalhao, std::vector<ProducaoDTO> &producoes)
{
    producoes.clear();
    sqlite3_stmt *stmt = nullptr;
    std::string sql = std::string(selectBase) + "WHERE p.codigo_talhao=? ORDER BY p.id DESC;";
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) return {false, sqlite3_errmsg(db)};
    sqlite3_bind_int(stmt, 1, codigoTalhao);
    while (sqlite3_step(stmt) == SQLITE_ROW) producoes.push_back(ler(stmt));
    sqlite3_finalize(stmt);
    return {true, "Producoes do talhao consultadas com sucesso."};
}

ResultadoOperacao servicoCadastrarProducao(sqlite3 *db, const ProducaoDTO &producao)
{
    if (producao.dataPlantio.empty()) return {false, "A data de plantio e obrigatoria."};
    ResultadoOperacao validacao = validar(db, producao);
    if (!validacao.sucesso) return validacao;

    sqlite3_stmt *stmt = nullptr;
    const char *sql = "INSERT INTO producoes(codigo_talhao,cultura,area,data_plantio,data_colheita_prevista,data_colheita_real,status,observacao) VALUES(?,?,?,?,?,?,?,?);";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return {false, sqlite3_errmsg(db)};

    sqlite3_bind_int(stmt, 1, producao.codigoTalhao);
    sqlite3_bind_text(stmt, 2, producao.cultura.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_double(stmt, 3, producao.area);
    sqlite3_bind_text(stmt, 4, dataIso(producao.dataPlantio).c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, dataIso(producao.dataColheitaPrevista).c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 6, dataIso(producao.dataColheitaReal).c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 7, producao.status.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 8, producao.observacao.c_str(), -1, SQLITE_TRANSIENT);

    bool sucesso = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return {sucesso, sucesso ? "Producao cadastrada com sucesso." : sqlite3_errmsg(db)};
}

ResultadoOperacao servicoEditarProducao(sqlite3 *db, const ProducaoDTO &producao)
{
    if (producao.id <= 0) return {false, "ID da producao invalido."};
    ResultadoOperacao validacao = validar(db, producao);
    if (!validacao.sucesso) return validacao;

    sqlite3_stmt *stmt = nullptr;
    const char *sql = "UPDATE producoes SET codigo_talhao=?,cultura=?,area=?,data_plantio=?,data_colheita_prevista=?,data_colheita_real=?,status=?,observacao=? WHERE id=?;";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return {false, sqlite3_errmsg(db)};

    sqlite3_bind_int(stmt, 1, producao.codigoTalhao);
    sqlite3_bind_text(stmt, 2, producao.cultura.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_double(stmt, 3, producao.area);
    sqlite3_bind_text(stmt, 4, dataIso(producao.dataPlantio).c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, dataIso(producao.dataColheitaPrevista).c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 6, dataIso(producao.dataColheitaReal).c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 7, producao.status.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 8, producao.observacao.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 9, producao.id);

    bool sucesso = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return {sucesso, sucesso ? "Producao atualizada com sucesso." : sqlite3_errmsg(db)};
}

ResultadoOperacao servicoExcluirProducao(sqlite3 *db, int id)
{
    sqlite3_stmt *stmt = nullptr;
    if (sqlite3_prepare_v2(db, "SELECT COUNT(*) FROM ocorrencias_pragas WHERE id_producao=?;", -1, &stmt, nullptr) != SQLITE_OK) return {false, sqlite3_errmsg(db)};
    sqlite3_bind_int(stmt, 1, id);
    int dependencias = sqlite3_step(stmt) == SQLITE_ROW ? sqlite3_column_int(stmt, 0) : 0;
    sqlite3_finalize(stmt);
    if (dependencias > 0) return {false, "A producao possui ocorrencias de pragas vinculadas."};

    if (sqlite3_prepare_v2(db, "DELETE FROM producoes WHERE id=?;", -1, &stmt, nullptr) != SQLITE_OK) return {false, sqlite3_errmsg(db)};
    sqlite3_bind_int(stmt, 1, id);
    bool sucesso = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return {sucesso, sucesso ? "Producao excluida com sucesso." : sqlite3_errmsg(db)};
}
