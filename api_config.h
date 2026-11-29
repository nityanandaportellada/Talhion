//Modulo de cabecalho responsavel pelas configuracoes utilizadas pela API do Talhion
#ifndef API_CONFIG_H
#define API_CONFIG_H

#include <string>

//Endereco utilizado pela API durante o desenvolvimento local
const std::string TALHION_API_HOST = "127.0.0.1";

//Porta utilizada pela API
const int TALHION_API_PORT = 8080;

//Origens locais aceitas pelo navegador durante o desenvolvimento
const std::string TALHION_FRONTEND_ORIGIN_LOCALHOST = "http://localhost:5173";
const std::string TALHION_FRONTEND_ORIGIN_IP = "http://127.0.0.1:5173";

#endif
