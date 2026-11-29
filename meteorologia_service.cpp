//Modulo responsavel pela integracao meteorologica e pela identificacao da cidade das coordenadas configuradas

#include "meteorologia_service.h"
#include "clima.h"
#include "talhoes_service.h"
#include <locale>
#include "configuracoes_service.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#endif

using json = nlohmann::json;

namespace {

struct CachePrevisao {
    bool valido = false;
    double latitude = 0.0;
    double longitude = 0.0;
    std::chrono::steady_clock::time_point criado;
    PrevisaoMeteorologicaDTO previsao;
};

struct CacheLocalizacao {
    bool valido = false;
    double latitude = 0.0;
    double longitude = 0.0;
    std::chrono::steady_clock::time_point criado;
    LocalizacaoDTO localizacao;
    ResultadoOperacao resultado{false, "Localizacao indisponivel."};
};

std::map<std::pair<double,double>, CachePrevisao> cachesPrevisao;
std::map<std::pair<double,double>, CacheLocalizacao> cachesLocalizacao;
std::mutex mutexPrevisao;
std::mutex mutexLocalizacao;

std::string dataDaHora(const std::string &valor)
{
    return valor.size() >= 10 ? valor.substr(0, 10) : valor;
}

#ifdef _WIN32
std::wstring paraWide(const std::string &texto)
{
    if (texto.empty()) return {};

    int tamanho = MultiByteToWideChar(CP_UTF8, 0, texto.c_str(), -1, nullptr, 0);
    if (tamanho <= 0) return std::wstring(texto.begin(), texto.end());

    std::wstring resultado(static_cast<std::size_t>(tamanho), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, texto.c_str(), -1, resultado.data(), tamanho);
    resultado.resize(static_cast<std::size_t>(tamanho - 1));
    return resultado;
}

ResultadoOperacao requisicaoHttps(
    const std::wstring &host,
    const std::string &caminho,
    std::string &corpo
)
{
    corpo.clear();

    HINTERNET sessao = WinHttpOpen(
        L"Talhion/0.7.1 (aplicacao academica local)",
        WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0
    );

    if (!sessao) return {false, "Nao foi possivel inicializar a comunicacao HTTPS."};

    WinHttpSetTimeouts(sessao, 5000, 5000, 10000, 10000);

    HINTERNET conexao = WinHttpConnect(sessao, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!conexao) {
        WinHttpCloseHandle(sessao);
        return {false, "Nao foi possivel conectar ao servico externo."};
    }

    std::wstring caminhoWide = paraWide(caminho);
    HINTERNET requisicao = WinHttpOpenRequest(
        conexao,
        L"GET",
        caminhoWide.c_str(),
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE
    );

    if (!requisicao) {
        WinHttpCloseHandle(conexao);
        WinHttpCloseHandle(sessao);
        return {false, "Nao foi possivel criar a requisicao HTTPS."};
    }

    const wchar_t *cabecalhos = L"Accept: application/json\r\nAccept-Language: pt-BR,pt;q=0.9,en;q=0.5\r\n";

    BOOL enviado = WinHttpSendRequest(
        requisicao,
        cabecalhos,
        static_cast<DWORD>(-1L),
        WINHTTP_NO_REQUEST_DATA,
        0,
        0,
        0
    );

    if (!enviado || !WinHttpReceiveResponse(requisicao, nullptr)) {
        WinHttpCloseHandle(requisicao);
        WinHttpCloseHandle(conexao);
        WinHttpCloseHandle(sessao);
        return {false, "Falha ao consultar o servico externo. Verifique a conexao com a internet."};
    }

    DWORD status = 0;
    DWORD tamanhoStatus = sizeof(status);
    WinHttpQueryHeaders(
        requisicao,
        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX,
        &status,
        &tamanhoStatus,
        WINHTTP_NO_HEADER_INDEX
    );

    if (status < 200 || status >= 300) {
        WinHttpCloseHandle(requisicao);
        WinHttpCloseHandle(conexao);
        WinHttpCloseHandle(sessao);
        return {false, "O servico externo retornou HTTP " + std::to_string(status) + "."};
    }

    for (;;) {
        DWORD disponivel = 0;
        if (!WinHttpQueryDataAvailable(requisicao, &disponivel)) break;
        if (disponivel == 0) break;

        std::string bloco(disponivel, '\0');
        DWORD lidos = 0;
        if (!WinHttpReadData(requisicao, bloco.data(), disponivel, &lidos)) break;
        bloco.resize(lidos);
        corpo += bloco;
    }

    WinHttpCloseHandle(requisicao);
    WinHttpCloseHandle(conexao);
    WinHttpCloseHandle(sessao);

    return corpo.empty()
        ? ResultadoOperacao{false, "O servico externo retornou uma resposta vazia."}
        : ResultadoOperacao{true, "Consulta externa concluida com sucesso."};
}
#else
ResultadoOperacao requisicaoHttps(const std::wstring &, const std::string &, std::string &)
{
    return {false, "A integracao externa desta versao foi configurada para Windows."};
}
#endif

ResultadoOperacao consultarOpenMeteo(double latitude, double longitude, PrevisaoMeteorologicaDTO &previsao)
{
    std::ostringstream caminho;
    caminho.imbue(std::locale::classic());
    caminho << std::fixed << std::setprecision(6)
            << "/v1/forecast?latitude=" << latitude
            << "&longitude=" << longitude
            << "&current=temperature_2m,relative_humidity_2m,precipitation,weather_code,wind_speed_10m"
            << "&hourly=relative_humidity_2m"
            << "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_sum,precipitation_probability_max,wind_speed_10m_max"
            << "&forecast_days=5&timezone=auto";

    std::string corpo;
    ResultadoOperacao http = requisicaoHttps(L"api.open-meteo.com", caminho.str(), corpo);
    if (!http.sucesso) return {false, "Falha ao consultar a previsao meteorologica: " + http.mensagem};

    try {
        json j = json::parse(corpo);

        previsao = {};
        previsao.latitude = latitude;
        previsao.longitude = longitude;
        previsao.timezone = j.value("timezone", "");

        if (!j.contains("current")) return {false,"Resposta sem dados atuais."};
        if (j.contains("current")) {
            const auto &atual = j["current"];
            for(const auto *campo:{"time","temperature_2m","relative_humidity_2m","precipitation","wind_speed_10m","weather_code"}) if(!atual.contains(campo)||atual.at(campo).is_null()) return {false,"Dados atuais incompletos."};
            previsao.atualizadoEm = atual.value("time", "");
            previsao.temperaturaAtual = atual.value("temperature_2m", 0.0);
            previsao.umidadeAtual = atual.value("relative_humidity_2m", 0.0);
            previsao.precipitacaoAtual = atual.value("precipitation", 0.0);
            previsao.ventoAtual = atual.value("wind_speed_10m", 0.0);
            previsao.codigoClimaAtual = atual.value("weather_code", 0);
        }

        const auto &daily = j.at("daily");
        const auto &datas = daily.at("time");

        std::map<std::string, std::pair<double,double>> umidades;
        if (j.contains("hourly")) {
            const auto &hourly = j["hourly"];
            const auto &horas = hourly.at("time");
            const auto &valoresUmidade = hourly.at("relative_humidity_2m");

            for (std::size_t i = 0; i < horas.size() && i < valoresUmidade.size(); ++i) {
                std::string data = dataDaHora(horas[i].get<std::string>());
                if(valoresUmidade[i].is_null()) continue;
                double u = valoresUmidade[i].get<double>();
                auto it = umidades.find(data);
                if (it == umidades.end()) umidades[data] = {u,u};
                else {
                    it->second.first = std::min(it->second.first, u);
                    it->second.second = std::max(it->second.second, u);
                }
            }
        }

        for (std::size_t i = 0; i < datas.size() && i < 5; ++i) {
            PrevisaoDiaDTO dia;
            dia.data = datas[i].get<std::string>();
            dia.codigoClima = daily.at("weather_code")[i].get<int>();
            dia.temperaturaMaxima = daily.at("temperature_2m_max")[i].get<double>();
            dia.temperaturaMinima = daily.at("temperature_2m_min")[i].get<double>();
            dia.precipitacao = daily.at("precipitation_sum")[i].get<double>();
            dia.probabilidadePrecipitacao = daily.at("precipitation_probability_max")[i].get<double>();
            dia.ventoMaximo = daily.at("wind_speed_10m_max")[i].get<double>();

            auto u = umidades.find(dia.data);
            if (u != umidades.end()) {
                dia.umidadeMinima = u->second.first;
                dia.umidadeMaxima = u->second.second;
            }

            if(u==umidades.end()) return {false,"Previsao sem dados de umidade."};
            previsao.dias.push_back(dia);
        }
    }
    catch (const std::exception &e) {
        return {false, std::string("Nao foi possivel interpretar a previsao meteorologica: ") + e.what()};
    }

    return {true, "Previsao meteorologica de cinco dias consultada com sucesso."};
}

std::string primeiroCampoEndereco(const json &endereco)
{
    static const char *campos[] = {
        "city", "town", "village", "municipality", "county"
    };

    for (const char *campo : campos) {
        if (endereco.contains(campo) && endereco[campo].is_string()) {
            return endereco[campo].get<std::string>();
        }
    }

    return {};
}

ResultadoOperacao consultarLocalizacao(double latitude, double longitude, LocalizacaoDTO &localizacao)
{
    std::ostringstream caminho;
    caminho.imbue(std::locale::classic());
    caminho << std::fixed << std::setprecision(6)
            << "/reverse?format=jsonv2&lat=" << latitude
            << "&lon=" << longitude
            << "&zoom=10&addressdetails=1&accept-language=pt-BR";

    std::string corpo;
    ResultadoOperacao http = requisicaoHttps(L"nominatim.openstreetmap.org", caminho.str(), corpo);
    if (!http.sucesso) return {false, "Falha ao identificar a cidade das coordenadas: " + http.mensagem};

    try {
        json j = json::parse(corpo);
        const json endereco = j.value("address", json::object());

        localizacao = {};
        localizacao.latitude = latitude;
        localizacao.longitude = longitude;
        localizacao.cidade = primeiroCampoEndereco(endereco);
        localizacao.estado = endereco.value("state", "");
        localizacao.pais = endereco.value("country", "");
        localizacao.nomeCompleto = j.value("display_name", "");

        if (localizacao.cidade.empty()) {
            return {false, "Nao foi possivel identificar uma cidade proxima para as coordenadas informadas."};
        }
    }
    catch (const std::exception &e) {
        return {false, std::string("Nao foi possivel interpretar a localizacao: ") + e.what()};
    }

    return {true, "Localizacao identificada com sucesso."};
}

}

static ResultadoOperacao consultarPrevisaoCoordenadas(double latitude, double longitude, PrevisaoMeteorologicaDTO &previsao);

ResultadoOperacao servicoObterPrevisaoMeteorologica(sqlite3 *db, PrevisaoMeteorologicaDTO &previsao)
{
    ConfiguracaoDTO config;
    ResultadoOperacao rc = servicoObterConfiguracoes(db, config);
    if (!rc.sucesso) return rc;

    if (!config.localizacaoConfigurada) {
        return {false, "Configure latitude e longitude em Configuracoes antes de consultar o clima."};
    }

    return consultarPrevisaoCoordenadas(config.latitude, config.longitude, previsao);
}

ResultadoOperacao servicoObterPrevisaoTalhao(sqlite3 *db, int codigo, PrevisaoMeteorologicaDTO &previsao)
{
    TalhaoDTO t;
    auto r = servicoBuscarTalhao(db, codigo, t);
    if (!r.sucesso) return r;
    if (!t.latitude || !t.longitude) return {false, "Informe as coordenadas do talhao " + t.nome + "."};
    auto resultado=consultarPrevisaoCoordenadas(*t.latitude,*t.longitude,previsao);
    if(!resultado.sucesso || previsao.atualizadoEm.empty()) return resultado;
    sqlite3_stmt *s=nullptr;
    if(sqlite3_prepare_v2(db,"INSERT OR IGNORE INTO clima_amostras(codigo_talhao,latitude,longitude,instante,temperatura,umidade,precipitacao,vento) VALUES(?,?,?,?,?,?,?,?)",-1,&s,nullptr)==SQLITE_OK){
        sqlite3_bind_int(s,1,codigo);sqlite3_bind_double(s,2,*t.latitude);sqlite3_bind_double(s,3,*t.longitude);sqlite3_bind_text(s,4,previsao.atualizadoEm.c_str(),-1,SQLITE_TRANSIENT);sqlite3_bind_double(s,5,previsao.temperaturaAtual);sqlite3_bind_double(s,6,previsao.umidadeAtual);sqlite3_bind_double(s,7,previsao.precipitacaoAtual);sqlite3_bind_double(s,8,previsao.ventoAtual);sqlite3_step(s);
    } sqlite3_finalize(s);s=nullptr;
    if(sqlite3_prepare_v2(db,"INSERT OR IGNORE INTO clima_previsoes(codigo_talhao,latitude,longitude,emitido_em,data,temp_min,temp_max,umid_min,umid_max,chuva,prob_chuva,vento) VALUES(?,?,?,?,?,?,?,?,?,?,?,?)",-1,&s,nullptr)==SQLITE_OK){
      for(const auto &d:previsao.dias){sqlite3_bind_int(s,1,codigo);sqlite3_bind_double(s,2,*t.latitude);sqlite3_bind_double(s,3,*t.longitude);sqlite3_bind_text(s,4,previsao.atualizadoEm.c_str(),-1,SQLITE_TRANSIENT);sqlite3_bind_text(s,5,d.data.c_str(),-1,SQLITE_TRANSIENT);sqlite3_bind_double(s,6,d.temperaturaMinima);sqlite3_bind_double(s,7,d.temperaturaMaxima);sqlite3_bind_double(s,8,d.umidadeMinima);sqlite3_bind_double(s,9,d.umidadeMaxima);sqlite3_bind_double(s,10,d.precipitacao);sqlite3_bind_double(s,11,d.probabilidadePrecipitacao);sqlite3_bind_double(s,12,d.ventoMaximo);sqlite3_step(s);sqlite3_reset(s);}
    } sqlite3_finalize(s); return resultado;
}

static ResultadoOperacao consultarPrevisaoCoordenadas(double latitude, double longitude, PrevisaoMeteorologicaDTO &previsao)
{
    if (!std::isfinite(latitude) || !std::isfinite(longitude) || std::abs(latitude)>90 || std::abs(longitude)>180) return {false, "Coordenadas invalidas."};
    std::lock_guard<std::mutex> lock(mutexPrevisao);
    auto &cachePrevisao = cachesPrevisao[{latitude, longitude}];
    const auto agora = std::chrono::steady_clock::now();

    if (cachePrevisao.valido
        && std::fabs(cachePrevisao.latitude - latitude) < 0.000001
        && std::fabs(cachePrevisao.longitude - longitude) < 0.000001
        && std::chrono::duration_cast<std::chrono::minutes>(agora - cachePrevisao.criado).count() < 15) {
        previsao = cachePrevisao.previsao;
        return {true, "Previsao meteorologica obtida do cache local."};
    }

    ResultadoOperacao resultado = consultarOpenMeteo(latitude, longitude, previsao);
    if (resultado.sucesso) {
        cachePrevisao.valido = true;
        cachePrevisao.latitude = latitude;
        cachePrevisao.longitude = longitude;
        cachePrevisao.criado = agora;
        cachePrevisao.previsao = previsao;
    }

    return resultado;
}

ResultadoOperacao servicoObterLocalizacaoConfigurada(sqlite3 *db, LocalizacaoDTO &localizacao)
{
    ConfiguracaoDTO config;
    ResultadoOperacao rc = servicoObterConfiguracoes(db, config);
    if (!rc.sucesso) return rc;

    if (!config.localizacaoConfigurada) {
        return {false, "Configure latitude e longitude antes de identificar a cidade."};
    }

    return servicoObterLocalizacaoCoordenadas(config.latitude, config.longitude, localizacao);
}

ResultadoOperacao servicoObterLocalizacaoCoordenadas(double latitude, double longitude, LocalizacaoDTO &localizacao)
{
    if (!std::isfinite(latitude) || !std::isfinite(longitude) || std::abs(latitude)>90 || std::abs(longitude)>180)
        return {false, "Coordenadas invalidas."};
    std::lock_guard<std::mutex> lock(mutexLocalizacao);
    auto &cache = cachesLocalizacao[{latitude, longitude}];
    const auto agora = std::chrono::steady_clock::now();
    if (cache.valido && agora - cache.criado < (cache.resultado.sucesso ? std::chrono::seconds(86400) : std::chrono::seconds(60))) {
        localizacao = cache.localizacao;
        return cache.resultado;
    }
    // Respeita o intervalo minimo entre consultas ao Nominatim.
    static auto proximaConsulta = std::chrono::steady_clock::now();
    std::this_thread::sleep_until(proximaConsulta);
    localizacao = {};
    auto resultado = consultarLocalizacao(latitude, longitude, localizacao);
    proximaConsulta = std::chrono::steady_clock::now() + std::chrono::seconds(1);
    cache.valido = true;
    cache.criado = std::chrono::steady_clock::now();
    cache.localizacao = localizacao;
    cache.resultado = resultado;
    return resultado;
}

int servicoRiscoTemperaturaPrevista(const PrevisaoMeteorologicaDTO &previsao)
{
    int pior = 1;
    for (const auto &dia : previsao.dias) {
        pior = std::max(pior, calcularRiscoTemperatura(static_cast<float>(dia.temperaturaMaxima)));
        pior = std::max(pior, calcularRiscoTemperatura(static_cast<float>(dia.temperaturaMinima)));
    }
    return pior;
}

int servicoRiscoUmidadePrevista(const PrevisaoMeteorologicaDTO &previsao)
{
    int pior = 1;
    for (const auto &dia : previsao.dias) {
        pior = std::max(pior, calcularRiscoUmidade(static_cast<float>(dia.umidadeMaxima)));
        pior = std::max(pior, calcularRiscoUmidade(static_cast<float>(dia.umidadeMinima)));
    }
    return pior;
}
