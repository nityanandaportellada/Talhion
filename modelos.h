//Modulo de cabecalho responsavel por definir os modelos de dados utilizados pela camada de servicos do Talhion
#ifndef MODELOS_H
#define MODELOS_H

#include <string>
#include <optional>
#include <vector>

struct TalhaoDTO {
    int codigo = 0;
    std::string nome;
    double area = 0.0;
    std::string plantacao;
    std::string localizacao;
    std::optional<double> latitude;
    std::optional<double> longitude;
};

struct PragaDTO {
    int codigo = 0;
    std::string nome;
    std::string descricao;
    int nivelRisco = 1;
    std::string imagem;
    std::string imagemCredito;
};

struct OcorrenciaPragaDTO {
    int codigo = 0;
    int codigoPraga = 0;
    int codigoTalhao = 0;
    int idProducao = 0;
    int nivelInfestacao = 1;
    double areaAfetada = 0.0;
    double incidenciaPercentual = 0.0;
    std::string data;
};

struct RegistroClimaDTO {
    int id = 0;
    int codigoTalhao = 0;
    double temperatura = 0.0;
    double umidade = 0.0;
    std::string data;
    std::string hora;
};

struct RiscoDiaPrevistoDTO {
    std::string data;
    int riscoTemperatura = 1;
    int riscoUmidade = 1;
    int riscoPraga = 1;
    int riscoFinal = 1;
    double percentual = 0.0;
    std::string classificacao;
    double temperaturaMaxima = 0.0;
    double temperaturaMinima = 0.0;
    double umidadeMaxima = 0.0;
    double umidadeMinima = 0.0;
    double probabilidadePrecipitacao = 0.0;
};

struct RiscoTalhaoDTO {
    bool disponivel = false;
    std::string motivo;
    int codigoTalhao = 0;
    std::string nomeTalhao;
    int riscoTemperatura = 1;
    int riscoUmidade = 1;
    int riscoPraga = 1;
    int riscoFinal = 1;
    double percentual = 0.0;
    std::string classificacao;
    std::vector<RiscoDiaPrevistoDTO> previsao5Dias;
};

struct AlertaDTO {
    int codigoTalhao = 0;
    std::string nomeTalhao;
    int riscoTemperatura = 1;
    int riscoUmidade = 1;
    int riscoPraga = 1;
    int riscoFinal = 1;
    std::string classificacao;
    std::string mensagem;
};

struct HistoricoOcorrenciaDTO {
    int codigoOcorrencia = 0;
    int codigoTalhao = 0;
    std::string nomeTalhao;
    std::string nomePraga;
    int nivelInfestacao = 0;
    double areaAfetada = 0.0;
    std::string data;
};

struct EvolucaoRiscoDTO {
    std::string data;
    bool possuiClima = false;
    double temperatura = 0.0;
    double umidade = 0.0;
    int riscoTemperatura = 1;
    int riscoUmidade = 1;
    int riscoPraga = 1;
    int riscoFinal = 1;
    std::string classificacao;
    std::string evolucao;
};

struct RelatorioClimaDTO {
    int codigoTalhao = 0;
    std::string nomeTalhao;
    std::string data;
    std::string hora;
    double temperatura = 0.0;
    double umidade = 0.0;
};

struct RelatorioPragaClimaDTO {
    int codigoTalhao = 0;
    std::string nomeTalhao;
    int codigoPraga = 0;
    std::string nomePraga;
    int nivelInfestacao = 0;
    double areaAfetada = 0.0;
    std::string dataOcorrencia;
    bool possuiClima = false;
    double temperatura = 0.0;
    double umidade = 0.0;
    std::string dataClima;
};

struct ResumoPeriodoDTO {
    std::string dataInicial;
    std::string dataFinal;
    int quantidadeRegistros = 0;
    double temperaturaMedia = 0.0;
    double umidadeMedia = 0.0;
    double maiorTemperatura = 0.0;
    double menorTemperatura = 0.0;
};

//Representa uma producao agricola vinculada a um talhao
struct ProducaoDTO {
    int id = 0;
    int codigoTalhao = 0;
    std::string nomeTalhao;
    std::string cultura;
    double area = 0.0;
    std::string dataPlantio;
    std::string dataColheitaPrevista;
    std::string dataColheitaReal;
    std::string status;
    std::string observacao;
    std::string criadoEm;
};

//Representa um usuario local do sistema
struct UsuarioDTO {
    int id = 0;
    std::string nome;
    std::string usuario;
    std::string perfil;
    bool ativo = true;
    bool deveTrocarSenha = false;
    std::string criadoEm;
};

//Representa as configuracoes persistentes do Talhion
struct ConfiguracaoDTO {
    std::string nomePropriedade = "Fazenda Talhion";
    std::string unidadeArea = "Hectares (ha)";
    std::string idioma = "Português (Brasil)";
    bool alertaPragas = true;
    bool alertaClima = true;
    bool alertaRisco = true;
    bool relatoriosAutomaticos = false;
    double latitude = 0.0;
    double longitude = 0.0;
    double pesoPragas = 0.50;
    double pesoClima = 0.30;
    double pesoHistorico = 0.20;
    bool localizacaoConfigurada = false;
};



//Representa a localizacao legivel correspondente as coordenadas configuradas
struct LocalizacaoDTO {
    double latitude = 0.0;
    double longitude = 0.0;
    std::string cidade;
    std::string estado;
    std::string pais;
    std::string nomeCompleto;
};

//Representa a previsao meteorologica diaria utilizada pelo Talhion
struct PrevisaoDiaDTO {
    std::string data;
    int codigoClima = 0;
    double temperaturaMaxima = 0.0;
    double temperaturaMinima = 0.0;
    double umidadeMaxima = 0.0;
    double umidadeMinima = 0.0;
    double probabilidadePrecipitacao = 0.0;
    double precipitacao = 0.0;
    double ventoMaximo = 0.0;
};

//Representa a previsao de cinco dias obtida para a localizacao configurada
struct PrevisaoMeteorologicaDTO {
    double latitude = 0.0;
    double longitude = 0.0;
    std::string timezone;
    std::string atualizadoEm;
    double temperaturaAtual = 0.0;
    double umidadeAtual = 0.0;
    double precipitacaoAtual = 0.0;
    double ventoAtual = 0.0;
    int codigoClimaAtual = 0;
    std::vector<PrevisaoDiaDTO> dias;
};

//Representa um alerta persistido no banco
struct NotificacaoDTO {
    int id = 0;
    std::string tipo;
    std::string severidade;
    std::string titulo;
    std::string mensagem;
    int codigoTalhao = 0;
    int idProducao = 0;
    bool lido = false;
    std::string estado;
    std::string criadoEm;
};

//Resumo consolidado apresentado no dashboard
struct DashboardResumoDTO {
    int producoesAtivas = 0;
    int alertasPragas = 0;
    int alertasClima = 0;
    int alertasRisco = 0;
    int alertasNaoLidos = 0;
    double temperaturaAtual = 0.0;
    double umidadeAtual = 0.0;
    bool possuiClima = false;
    double riscoPercentual = 0.0;
    std::string riscoClassificacao = "INDISPONIVEL";
    int talhoesTotal = 0;
    int talhoesRiscoAlto = 0;
    int talhoesSemRisco = 0;
    double areaTotal = 0;
    double areaCultivada = 0;
};

struct PontoRiscoDTO {
    std::string data;
    double percentual = 0.0;
};

#endif
