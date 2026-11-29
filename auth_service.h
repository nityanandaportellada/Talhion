//Modulo de cabecalho responsavel pela autenticacao e gerenciamento local de usuarios
#ifndef AUTH_SERVICE_H
#define AUTH_SERVICE_H

#include <sqlite3.h>
#include <string>
#include <vector>

#include "modelos.h"
#include "resultado.h"

bool servicoPossuiUsuarios(sqlite3 *db);
ResultadoOperacao servicoConfigurarPrimeiroUsuario(sqlite3 *db, const std::string &nome, const std::string &usuario, const std::string &senha, UsuarioDTO &criado);
ResultadoOperacao servicoLogin(sqlite3 *db, const std::string &usuario, const std::string &senha, std::string &token, UsuarioDTO &dadosUsuario);
ResultadoOperacao servicoLogout(sqlite3 *db, const std::string &token);
ResultadoOperacao servicoUsuarioDaSessao(sqlite3 *db, const std::string &token, UsuarioDTO &usuario);
ResultadoOperacao servicoListarUsuarios(sqlite3 *db, std::vector<UsuarioDTO> &usuarios);
ResultadoOperacao servicoCriarUsuario(sqlite3 *db, const std::string &nome, const std::string &usuario, const std::string &senha, const std::string &perfil, UsuarioDTO &criado);
ResultadoOperacao servicoEditarUsuario(sqlite3 *db, const UsuarioDTO &usuario);
ResultadoOperacao servicoAlterarSenha(sqlite3 *db, int id, const std::string &novaSenha);
ResultadoOperacao servicoExcluirUsuario(sqlite3 *db, int id, int usuarioLogadoId);

#endif
