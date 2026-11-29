//Modulo de cabecalho responsavel pela integracao meteorologica e pela identificacao da localizacao do Talhion
#ifndef METEOROLOGIA_SERVICE_H
#define METEOROLOGIA_SERVICE_H

#include <sqlite3.h>
#include "modelos.h"
#include "resultado.h"

//Consulta a previsao meteorologica de cinco dias usando a latitude e longitude salvas nas configuracoes
ResultadoOperacao servicoObterPrevisaoMeteorologica(sqlite3 *db, PrevisaoMeteorologicaDTO &previsao);

ResultadoOperacao servicoObterPrevisaoTalhao(sqlite3 *db, int codigo, PrevisaoMeteorologicaDTO &previsao);

//Converte as coordenadas configuradas em cidade, estado e pais para apresentacao na interface
ResultadoOperacao servicoObterLocalizacaoConfigurada(sqlite3 *db, LocalizacaoDTO &localizacao);

ResultadoOperacao servicoObterLocalizacaoCoordenadas(double latitude, double longitude, LocalizacaoDTO &localizacao);

//Calcula os piores fatores climaticos previstos nos proximos cinco dias
int servicoRiscoTemperaturaPrevista(const PrevisaoMeteorologicaDTO &previsao);
int servicoRiscoUmidadePrevista(const PrevisaoMeteorologicaDTO &previsao);

#endif
