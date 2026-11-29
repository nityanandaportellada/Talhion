export type ApiEnvelope<T> = {
  sucesso: boolean
  codigo?: string
  mensagem?: string
  dados?: T
}

export type Usuario = {
  id: number
  nome: string
  usuario: string
  perfil: 'ADMIN' | 'PRODUTOR' | 'AGRONOMO' | 'OPERADOR'
  ativo: boolean
  deveTrocarSenha: boolean
  criadoEm: string
}

export type AuthStatus = { configurado: boolean }
export type LoginResponse = { token: string; usuario: Usuario }

export type Talhao = {
  codigo: number
  nome: string
  area: number
  plantacao: string
  localizacao: string
  latitude: number | null
  longitude: number | null
}

export type Producao = {
  id: number
  codigoTalhao: number
  nomeTalhao: string
  cultura: string
  area: number
  dataPlantio: string
  dataColheitaPrevista: string
  dataColheitaReal: string
  status: 'PLANEJADA' | 'EM_ANDAMENTO' | 'CONCLUIDA' | 'CANCELADA'
  observacao: string
  criadoEm: string
}

export type Praga = {
  codigo: number
  nome: string
  descricao: string
  nivelRisco: number
  imagem?: string
  imagemCredito?: string
}

export type Ocorrencia = {
  codigo: number
  codigoPraga: number
  codigoTalhao: number
  idProducao: number
  nivelInfestacao: number
  areaAfetada: number
  incidenciaPercentual: number
  data: string
}

export type PrevisaoDia = {
  data: string
  codigoClima: number
  temperaturaMaxima: number
  temperaturaMinima: number
  umidadeMaxima: number
  umidadeMinima: number
  probabilidadePrecipitacao: number
  precipitacao: number
  ventoMaximo: number
}

export type PrevisaoMeteorologica = {
  latitude: number
  longitude: number
  timezone: string
  atualizadoEm: string
  atual: {
    temperatura: number
    umidade: number
    precipitacao: number
    vento: number
    codigoClima: number
  }
  dias: PrevisaoDia[]
}


export type Localizacao = {
  latitude: number
  longitude: number
  cidade: string
  estado: string
  pais: string
  nomeCompleto: string
}

export type RiscoDiaPrevisto = {
  data: string
  riscoTemperatura: number
  riscoUmidade: number
  riscoPraga: number
  riscoFinal: number
  percentual: number
  classificacao: string
  temperaturaMaxima: number
  temperaturaMinima: number
  umidadeMaxima: number
  umidadeMinima: number
  probabilidadePrecipitacao: number
}

export type RiscoTalhao = {
  disponivel: boolean
  motivo: string
  codigoTalhao: number
  nomeTalhao: string
  riscoTemperatura: number
  riscoUmidade: number
  riscoPraga: number
  riscoFinal: number
  percentual: number
  classificacao: string
  composicao?: { pragas: number; clima: number }
  previsao5Dias: RiscoDiaPrevisto[]
}

export type Alerta = {
  estado: string
  id: number
  tipo: 'PRAGA' | 'CLIMA' | 'RISCO' | 'SISTEMA'
  severidade: 'INFO' | 'BAIXO' | 'MEDIO' | 'ALTO' | 'CRITICO'
  titulo: string
  mensagem: string
  codigoTalhao: number
  idProducao: number
  lido: boolean
  criadoEm: string
}

export type Historico = {
  codigoOcorrencia: number
  codigoTalhao: number
  nomeTalhao: string
  nomePraga: string
  nivelInfestacao: number
  areaAfetada: number
  data: string
}

export type AppSettings = {
  nomePropriedade: string
  unidadeArea: string
  idioma: string
  alertasPragas: boolean
  alertasClima: boolean
  alertasRisco: boolean
  relatoriosAutomaticos: boolean
  latitude: number
  longitude: number
  pesoPragas: number
  pesoClima: number
  pesoHistorico: number
  localizacaoConfigurada: boolean
}

export type DashboardResumo = {
  talhoesTotal:number
  talhoesRiscoAlto:number
  talhoesSemRisco:number
  areaTotal:number
  areaCultivada:number
  producoesAtivas: number
  alertasPragas: number
  alertasClima: number
  alertasRisco: number
  alertasNaoLidos: number
  possuiClima: boolean
  temperaturaAtual: number
  umidadeAtual: number
  riscoPercentual: number
  riscoClassificacao: string
}

export type PontoRisco = { data: string; percentual: number }
