//Modulo responsavel pelas regras de negocio e persistencia dos talhoes

#include "talhoes_service.h"

#include <sstream>
#include <cmath>
#include <iomanip>
#include <locale>

namespace {

ResultadoOperacao validarTalhao(const TalhaoDTO &talhao)
{
    if (talhao.codigo <= 0) return {false, "O codigo do talhao deve ser maior que zero."};
    if (talhao.nome.empty()) return {false, "O nome do talhao e obrigatorio."};
    if (talhao.area <= 0.0) return {false, "A area do talhao deve ser maior que zero."};
    if (!talhao.latitude || !talhao.longitude || !std::isfinite(*talhao.latitude) || !std::isfinite(*talhao.longitude) || std::abs(*talhao.latitude) > 90 || std::abs(*talhao.longitude) > 180) return {false, "Informe latitude (-90 a 90) e longitude (-180 a 180) validas."};
    return {true, "Dados validos."};
}

std::string coordenadas(const TalhaoDTO &t)
{
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(6) << *t.latitude << ", " << *t.longitude;
    return out.str();
}

int contarDependencias(sqlite3 *db, const std::string &sql, int codigo)
{
    sqlite3_stmt *stmt = nullptr;
    int quantidade = 0;

    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int(stmt, 1, codigo);
        if (sqlite3_step(stmt) == SQLITE_ROW) quantidade = sqlite3_column_int(stmt, 0);
    }

    sqlite3_finalize(stmt);
    return quantidade;
}

std::string textoQuantidade(int quantidade, const std::string &singular, const std::string &plural)
{
    return std::to_string(quantidade) + " " + (quantidade == 1 ? singular : plural);
}

}

ResultadoOperacao servicoCadastrarTalhao(sqlite3 *db, const TalhaoDTO &talhao)
{
    ResultadoOperacao validacao = validarTalhao(talhao);
    if (!validacao.sucesso) return validacao;

    TalhaoDTO existente;
    if (servicoBuscarTalhao(db, talhao.codigo, existente).sucesso) {
        return {false, "Ja existe um talhao com este codigo."};
    }

    sqlite3_stmt *stmt = nullptr;
    const char *sql = "INSERT INTO talhoes(codigo,nome,area,plantacao,localizacao,latitude,longitude) VALUES(?,?,?,?,?,?,?);";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db)};
    }

    sqlite3_bind_int(stmt, 1, talhao.codigo);
    sqlite3_bind_text(stmt, 2, talhao.nome.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_double(stmt, 3, talhao.area);
    sqlite3_bind_text(stmt, 4, "", -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 5, coordenadas(talhao).c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_double(stmt, 6, *talhao.latitude);
    sqlite3_bind_double(stmt, 7, *talhao.longitude);

    const bool sucesso = sqlite3_step(stmt) == SQLITE_DONE;
    const std::string mensagem = sucesso ? "Talhao cadastrado com sucesso." : sqlite3_errmsg(db);
    sqlite3_finalize(stmt);
    return {sucesso, mensagem};
}

ResultadoOperacao servicoEditarTalhao(sqlite3 *db, const TalhaoDTO &talhao)
{
    ResultadoOperacao validacao = validarTalhao(talhao);
    if (!validacao.sucesso) return validacao;

    TalhaoDTO existente;
    ResultadoOperacao busca = servicoBuscarTalhao(db, talhao.codigo, existente);
    if (!busca.sucesso) return busca;

    sqlite3_stmt *stmt = nullptr;
    const char *sql = "UPDATE talhoes SET nome=?,area=?,localizacao=?,latitude=?,longitude=? WHERE codigo=?;";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db)};
    }

    sqlite3_bind_text(stmt, 1, talhao.nome.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_double(stmt, 2, talhao.area);
    sqlite3_bind_text(stmt, 3, coordenadas(talhao).c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_double(stmt, 4, *talhao.latitude);
    sqlite3_bind_double(stmt, 5, *talhao.longitude);
    sqlite3_bind_int(stmt, 6, talhao.codigo);

    const bool sucesso = sqlite3_step(stmt) == SQLITE_DONE;
    const std::string mensagem = sucesso ? "Talhao atualizado com sucesso." : sqlite3_errmsg(db);
    sqlite3_finalize(stmt);
    return {sucesso, mensagem};
}

ResultadoOperacao servicoExcluirTalhao(sqlite3 *db, int codigo)
{
    TalhaoDTO existente;
    ResultadoOperacao busca = servicoBuscarTalhao(db, codigo, existente);
    if (!busca.sucesso) return busca;

    const int producoes = contarDependencias(db, "SELECT COUNT(*) FROM producoes WHERE codigo_talhao=?;", codigo);
    const int ocorrencias = contarDependencias(db, "SELECT COUNT(*) FROM ocorrencias_pragas WHERE codigo_talhao=?;", codigo);
    const int climas = contarDependencias(db, "SELECT COUNT(*) FROM clima WHERE codigo_talhao=?;", codigo);
    const int alertas = contarDependencias(db, "SELECT COUNT(*) FROM alertas_persistidos WHERE codigo_talhao=?;", codigo);

    if (producoes > 0 || ocorrencias > 0 || climas > 0 || alertas > 0) {
        std::ostringstream mensagem;
        mensagem << "Nao e possivel excluir o talhao porque existem registros vinculados: ";

        bool primeiro = true;
        auto adicionar = [&](int quantidade, const std::string &singular, const std::string &plural) {
            if (quantidade <= 0) return;
            if (!primeiro) mensagem << ", ";
            mensagem << textoQuantidade(quantidade, singular, plural);
            primeiro = false;
        };

        adicionar(producoes, "producao", "producoes");
        adicionar(ocorrencias, "ocorrencia de praga", "ocorrencias de pragas");
        adicionar(climas, "registro climatico legado", "registros climaticos legados");
        adicionar(alertas, "alerta", "alertas");
        mensagem << ". Remova ou desvincule esses registros antes de excluir o talhao.";

        return {false, mensagem.str()};
    }

    sqlite3_stmt *stmt = nullptr;
    if (sqlite3_prepare_v2(db, "DELETE FROM talhoes WHERE codigo=?;", -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db)};
    }

    sqlite3_bind_int(stmt, 1, codigo);
    const bool sucesso = sqlite3_step(stmt) == SQLITE_DONE;
    const std::string mensagem = sucesso ? "Talhao excluido com sucesso." : sqlite3_errmsg(db);
    sqlite3_finalize(stmt);
    return {sucesso, mensagem};
}

ResultadoOperacao servicoBuscarTalhao(sqlite3 *db, int codigo, TalhaoDTO &talhao)
{
    sqlite3_stmt *stmt = nullptr;
    const char *sql = "SELECT codigo,nome,area,plantacao,localizacao,latitude,longitude FROM talhoes WHERE codigo=?;";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db)};
    }

    sqlite3_bind_int(stmt, 1, codigo);

    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return {false, "Talhao nao encontrado."};
    }

    talhao.codigo = sqlite3_column_int(stmt, 0);
    const unsigned char *nome = sqlite3_column_text(stmt, 1);
    talhao.nome = nome ? reinterpret_cast<const char *>(nome) : "";
    talhao.area = sqlite3_column_double(stmt, 2);
    const unsigned char *plantacao = sqlite3_column_text(stmt, 3);
    talhao.plantacao = plantacao ? reinterpret_cast<const char *>(plantacao) : "";
    const unsigned char *localizacao = sqlite3_column_text(stmt, 4);
    talhao.localizacao = localizacao ? reinterpret_cast<const char *>(localizacao) : "";
    talhao.latitude = sqlite3_column_type(stmt, 5) == SQLITE_NULL ? std::nullopt : std::optional<double>(sqlite3_column_double(stmt, 5));
    talhao.longitude = sqlite3_column_type(stmt, 6) == SQLITE_NULL ? std::nullopt : std::optional<double>(sqlite3_column_double(stmt, 6));

    sqlite3_finalize(stmt);
    return {true, "Talhao encontrado."};
}

ResultadoOperacao servicoListarTalhoes(sqlite3 *db, std::vector<TalhaoDTO> &talhoes)
{
    talhoes.clear();

    sqlite3_stmt *stmt = nullptr;
    const char *sql = "SELECT codigo,nome,area,plantacao,localizacao,latitude,longitude FROM talhoes ORDER BY codigo;";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db)};
    }

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        TalhaoDTO talhao;
        talhao.codigo = sqlite3_column_int(stmt, 0);
        const unsigned char *nome = sqlite3_column_text(stmt, 1);
        talhao.nome = nome ? reinterpret_cast<const char *>(nome) : "";
        talhao.area = sqlite3_column_double(stmt, 2);
        const unsigned char *plantacao = sqlite3_column_text(stmt, 3);
        talhao.plantacao = plantacao ? reinterpret_cast<const char *>(plantacao) : "";
        const unsigned char *localizacao = sqlite3_column_text(stmt, 4);
        talhao.localizacao = localizacao ? reinterpret_cast<const char *>(localizacao) : "";
    talhao.latitude = sqlite3_column_type(stmt, 5) == SQLITE_NULL ? std::nullopt : std::optional<double>(sqlite3_column_double(stmt, 5));
    talhao.longitude = sqlite3_column_type(stmt, 6) == SQLITE_NULL ? std::nullopt : std::optional<double>(sqlite3_column_double(stmt, 6));
        talhoes.push_back(talhao);
    }

    sqlite3_finalize(stmt);
    return {true, "Talhoes consultados com sucesso."};
}
