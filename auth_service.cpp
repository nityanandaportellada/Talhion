//Modulo responsavel pela autenticacao local e pelo gerenciamento dos usuarios do Talhion

#include "auth_service.h"

#include <array>
#include <iomanip>
#include <functional>
#include <random>
#include <sstream>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#endif

namespace {

std::string bytesParaHex(const unsigned char *dados, std::size_t tamanho)
{
    std::ostringstream saida;
    saida << std::hex << std::setfill('0');

    for (std::size_t i = 0; i < tamanho; ++i) {
        saida << std::setw(2) << static_cast<int>(dados[i]);
    }

    return saida.str();
}

std::string gerarAleatorioHex(std::size_t bytes)
{
    std::vector<unsigned char> dados(bytes);

#ifdef _WIN32
    if (BCryptGenRandom(nullptr, dados.data(), static_cast<ULONG>(dados.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0) {
        return bytesParaHex(dados.data(), dados.size());
    }
#endif

    std::random_device rd;
    for (auto &valor : dados) {
        valor = static_cast<unsigned char>(rd() & 0xFF);
    }

    return bytesParaHex(dados.data(), dados.size());
}

std::string hashSenha(const std::string &senha, const std::string &salt)
{
#ifdef _WIN32
    BCRYPT_ALG_HANDLE algoritmo = nullptr;
    std::array<unsigned char, 32> resultado{};

    if (BCryptOpenAlgorithmProvider(&algoritmo, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) != 0) {
        return {};
    }

    NTSTATUS status = BCryptDeriveKeyPBKDF2(
        algoritmo,
        reinterpret_cast<PUCHAR>(const_cast<char *>(senha.data())),
        static_cast<ULONG>(senha.size()),
        reinterpret_cast<PUCHAR>(const_cast<char *>(salt.data())),
        static_cast<ULONG>(salt.size()),
        100000,
        resultado.data(),
        static_cast<ULONG>(resultado.size()),
        0
    );

    BCryptCloseAlgorithmProvider(algoritmo, 0);

    if (status != 0) {
        return {};
    }

    return bytesParaHex(resultado.data(), resultado.size());
#else
    std::hash<std::string> h;
    std::size_t valor = h(salt + ":" + senha);
    for (int i = 0; i < 10000; ++i) {
        valor = h(std::to_string(valor) + salt);
    }
    std::ostringstream saida;
    saida << std::hex << valor;
    return saida.str();
#endif
}

bool senhaValida(const std::string &senha)
{
    return senha.size() >= 8;
}

UsuarioDTO lerUsuario(sqlite3_stmt *stmt)
{
    UsuarioDTO usuario;
    usuario.id = sqlite3_column_int(stmt, 0);
    usuario.nome = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 1));
    usuario.usuario = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 2));
    usuario.perfil = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 3));
    usuario.ativo = sqlite3_column_int(stmt, 4) != 0;
    usuario.deveTrocarSenha = sqlite3_column_int(stmt, 5) != 0;

    const unsigned char *criado = sqlite3_column_text(stmt, 6);
    usuario.criadoEm = criado ? reinterpret_cast<const char *>(criado) : "";
    return usuario;
}

ResultadoOperacao buscarUsuarioPorId(sqlite3 *db, int id, UsuarioDTO &usuario)
{
    sqlite3_stmt *stmt = nullptr;
    const char *sql = "SELECT id,nome,usuario,perfil,ativo,deve_trocar_senha,criado_em FROM usuarios WHERE id=?;";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db)};
    }

    sqlite3_bind_int(stmt, 1, id);

    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return {false, "Usuario nao encontrado."};
    }

    usuario = lerUsuario(stmt);
    sqlite3_finalize(stmt);
    return {true, "Usuario encontrado."};
}

}

bool servicoPossuiUsuarios(sqlite3 *db)
{
    sqlite3_stmt *stmt = nullptr;
    int quantidade = 0;

    if (sqlite3_prepare_v2(db, "SELECT COUNT(*) FROM usuarios;", -1, &stmt, nullptr) == SQLITE_OK && sqlite3_step(stmt) == SQLITE_ROW) {
        quantidade = sqlite3_column_int(stmt, 0);
    }

    sqlite3_finalize(stmt);
    return quantidade > 0;
}

ResultadoOperacao servicoCriarUsuario(
    sqlite3 *db,
    const std::string &nome,
    const std::string &usuario,
    const std::string &senha,
    const std::string &perfil,
    UsuarioDTO &criado
)
{
    if (nome.empty() || usuario.empty()) {
        return {false, "Nome e usuario sao obrigatorios."};
    }

    if (!senhaValida(senha)) {
        return {false, "A senha deve possuir pelo menos 8 caracteres."};
    }

    if (perfil != "ADMIN" && perfil != "PRODUTOR" && perfil != "AGRONOMO" && perfil != "OPERADOR") {
        return {false, "Perfil invalido."};
    }

    const std::string salt = gerarAleatorioHex(16);
    const std::string senhaHash = hashSenha(senha, salt);

    if (senhaHash.empty()) {
        return {false, "Nao foi possivel proteger a senha."};
    }

    sqlite3_stmt *stmt = nullptr;
    const char *sql = "INSERT INTO usuarios(nome,usuario,senha_hash,senha_salt,perfil,ativo,deve_trocar_senha) VALUES(?,?,?,?,?,1,0);";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db)};
    }

    sqlite3_bind_text(stmt, 1, nome.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, usuario.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, senhaHash.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, salt.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, perfil.c_str(), -1, SQLITE_TRANSIENT);

    const bool sucesso = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);

    if (!sucesso) {
        return {false, sqlite3_errmsg(db)};
    }

    return buscarUsuarioPorId(db, static_cast<int>(sqlite3_last_insert_rowid(db)), criado);
}

ResultadoOperacao servicoConfigurarPrimeiroUsuario(
    sqlite3 *db,
    const std::string &nome,
    const std::string &usuario,
    const std::string &senha,
    UsuarioDTO &criado
)
{
    if (servicoPossuiUsuarios(db)) {
        return {false, "O primeiro usuario ja foi configurado."};
    }

    return servicoCriarUsuario(db, nome, usuario, senha, "ADMIN", criado);
}

ResultadoOperacao servicoLogin(
    sqlite3 *db,
    const std::string &usuario,
    const std::string &senha,
    std::string &token,
    UsuarioDTO &dadosUsuario
)
{
    sqlite3_stmt *stmt = nullptr;
    const char *sql = "SELECT id,nome,usuario,perfil,ativo,deve_trocar_senha,criado_em,senha_hash,senha_salt FROM usuarios WHERE usuario=?;";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db)};
    }

    sqlite3_bind_text(stmt, 1, usuario.c_str(), -1, SQLITE_TRANSIENT);

    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return {false, "Usuario ou senha invalidos."};
    }

    dadosUsuario = lerUsuario(stmt);
    const std::string senhaHash = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 7));
    const std::string salt = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 8));
    sqlite3_finalize(stmt);

    if (!dadosUsuario.ativo || hashSenha(senha, salt) != senhaHash) {
        return {false, "Usuario ou senha invalidos."};
    }

    token = gerarAleatorioHex(32);

    sqlite3_stmt *sessao = nullptr;
    if (sqlite3_prepare_v2(db, "INSERT INTO sessoes(token,usuario_id) VALUES(?,?);", -1, &sessao, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db)};
    }

    sqlite3_bind_text(sessao, 1, token.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(sessao, 2, dadosUsuario.id);
    const bool sucesso = sqlite3_step(sessao) == SQLITE_DONE;
    sqlite3_finalize(sessao);

    return sucesso ? ResultadoOperacao{true, "Login realizado com sucesso."} : ResultadoOperacao{false, sqlite3_errmsg(db)};
}

ResultadoOperacao servicoLogout(sqlite3 *db, const std::string &token)
{
    sqlite3_stmt *stmt = nullptr;

    if (sqlite3_prepare_v2(db, "DELETE FROM sessoes WHERE token=?;", -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db)};
    }

    sqlite3_bind_text(stmt, 1, token.c_str(), -1, SQLITE_TRANSIENT);
    const bool sucesso = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return {sucesso, sucesso ? "Sessao encerrada." : sqlite3_errmsg(db)};
}

ResultadoOperacao servicoUsuarioDaSessao(sqlite3 *db, const std::string &token, UsuarioDTO &usuario)
{
    sqlite3_stmt *stmt = nullptr;
    const char *sql =
        "SELECT u.id,u.nome,u.usuario,u.perfil,u.ativo,u.deve_trocar_senha,u.criado_em "
        "FROM sessoes s INNER JOIN usuarios u ON u.id=s.usuario_id WHERE s.token=? AND u.ativo=1 AND s.criado_em > datetime('now','-24 hours');";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db)};
    }

    sqlite3_bind_text(stmt, 1, token.c_str(), -1, SQLITE_TRANSIENT);

    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return {false, "Sessao invalida ou expirada."};
    }

    usuario = lerUsuario(stmt);
    sqlite3_finalize(stmt);
    return {true, "Sessao valida."};
}

ResultadoOperacao servicoListarUsuarios(sqlite3 *db, std::vector<UsuarioDTO> &usuarios)
{
    usuarios.clear();
    sqlite3_stmt *stmt = nullptr;

    if (sqlite3_prepare_v2(db, "SELECT id,nome,usuario,perfil,ativo,deve_trocar_senha,criado_em FROM usuarios ORDER BY nome;", -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db)};
    }

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        usuarios.push_back(lerUsuario(stmt));
    }

    sqlite3_finalize(stmt);
    return {true, "Usuarios consultados com sucesso."};
}

ResultadoOperacao servicoEditarUsuario(sqlite3 *db, const UsuarioDTO &usuario)
{
    if (usuario.perfil!="ADMIN" && usuario.perfil!="PRODUTOR" && usuario.perfil!="AGRONOMO" && usuario.perfil!="OPERADOR") return {false,"Perfil invalido."};
    if (usuario.id <= 0 || usuario.nome.empty() || usuario.usuario.empty()) {
        return {false, "Dados do usuario invalidos."};
    }

    sqlite3_stmt *stmt = nullptr;
    const char *sql = "UPDATE usuarios SET nome=?,usuario=?,perfil=?,ativo=?,atualizado_em=CURRENT_TIMESTAMP WHERE id=?;";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db)};
    }

    sqlite3_bind_text(stmt, 1, usuario.nome.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, usuario.usuario.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, usuario.perfil.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 4, usuario.ativo ? 1 : 0);
    sqlite3_bind_int(stmt, 5, usuario.id);
    const bool sucesso = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return {sucesso, sucesso ? "Usuario atualizado com sucesso." : sqlite3_errmsg(db)};
}

ResultadoOperacao servicoAlterarSenha(sqlite3 *db, int id, const std::string &novaSenha)
{
    if (!senhaValida(novaSenha)) {
        return {false, "A senha deve possuir pelo menos 8 caracteres."};
    }

    const std::string salt = gerarAleatorioHex(16);
    const std::string senhaHash = hashSenha(novaSenha, salt);
    sqlite3_stmt *stmt = nullptr;

    if (sqlite3_prepare_v2(db, "UPDATE usuarios SET senha_hash=?,senha_salt=?,deve_trocar_senha=0,atualizado_em=CURRENT_TIMESTAMP WHERE id=?;", -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db)};
    }

    sqlite3_bind_text(stmt, 1, senhaHash.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, salt.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 3, id);
    const bool sucesso = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return {sucesso, sucesso ? "Senha atualizada com sucesso." : sqlite3_errmsg(db)};
}

ResultadoOperacao servicoExcluirUsuario(sqlite3 *db, int id, int usuarioLogadoId)
{
    if (id == usuarioLogadoId) {
        return {false, "Nao e permitido excluir o usuario atualmente autenticado."};
    }

    sqlite3_stmt *stmt = nullptr;
    if (sqlite3_prepare_v2(db, "DELETE FROM usuarios WHERE id=?;", -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db)};
    }

    sqlite3_bind_int(stmt, 1, id);
    const bool sucesso = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return {sucesso, sucesso ? "Usuario excluido com sucesso." : sqlite3_errmsg(db)};
}
