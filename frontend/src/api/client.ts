import type {
  Alerta,
  ApiEnvelope,
  AppSettings,
  AuthStatus,
  DashboardResumo,
  Historico,
  LoginResponse,
  Localizacao,
  Ocorrencia,
  PontoRisco,
  Praga,
  Producao,
  PrevisaoMeteorologica,
  RiscoTalhao,
  Talhao,
  Usuario,
} from '../types'

const API_URL = import.meta.env.VITE_API_URL ?? 'http://127.0.0.1:8080'

function getToken() {
  return localStorage.getItem('talhion.token') ?? sessionStorage.getItem('talhion.token') ?? ''
}

export function salvarToken(token: string, lembrar: boolean) {
  localStorage.removeItem('talhion.token')
  sessionStorage.removeItem('talhion.token')
  ;(lembrar ? localStorage : sessionStorage).setItem('talhion.token', token)
}

export function limparToken() {
  localStorage.removeItem('talhion.token')
  sessionStorage.removeItem('talhion.token')
}

async function request<T>(path: string, options?: RequestInit): Promise<T> {
  const token = getToken()
  const response = await fetch(`${API_URL}${path}`, {
    ...options,
    headers: {
      'Content-Type': 'application/json',
      ...(token ? { Authorization: `Bearer ${token}` } : {}),
      ...(options?.headers ?? {}),
    },
  })

  const payload = (await response.json()) as ApiEnvelope<T>

  if (!response.ok || payload.sucesso === false) {
    if (response.status === 401) limparToken()
    throw new Error(payload.mensagem ?? `Erro HTTP ${response.status}`)
  }

  return (payload.dados ?? (payload as unknown as T)) as T
}

async function download(path: string, nomeArquivo: string) {
  const token = getToken()
  const response = await fetch(`${API_URL}${path}`, {
    headers: token ? { Authorization: `Bearer ${token}` } : {},
  })
  if (!response.ok) throw new Error(`Não foi possível baixar o arquivo (${response.status}).`)
  const blob = await response.blob()
  const url = URL.createObjectURL(blob)
  const a = document.createElement('a')
  a.href = url
  a.download = nomeArquivo
  document.body.appendChild(a)
  a.click()
  a.remove()
  URL.revokeObjectURL(url)
}

export const api = {
  agroListar: (mod: string) => request<Record<string,string|number|null>[]>(`/api/agro/${mod}`),
  agroSalvar: (mod: string, dados: Record<string,string|number|null>) => request(`/api/agro/${mod}${dados.id?`/${dados.id}`:''}`, {method:dados.id?'PUT':'POST',body:JSON.stringify(dados)}),
  agroExcluir: (mod: string,id:number) => request(`/api/agro/${mod}/${id}`, {method:'DELETE'}),
  agroReferencias: () => request<Record<string,{id:number;label:string}[]>>('/api/agro-referencias'),
  agroIndicadores: () => request<Record<string,Record<string,string|number|null>[]>>('/api/agro-indicadores'),
  agroRiscoDetalhado: () => request<{producao:number;talhao:number;cultura:string;praga:string|null;fase:string|null;data_monitoramento:string|null;fonte:string|null;motivo?:string;dias:{data:string;indice:number;clima:number}[]}[]>('/api/agro-risco-detalhado'),
  health: () => request<{ sistema: string; versao: string; api: string; banco: string; schema: number }>('/api/health'),

  authStatus: () => request<AuthStatus>('/api/auth/status'),
  configurarPrimeiroUsuario: (dados: { nome: string; usuario: string; senha: string }) =>
    request<Usuario>('/api/auth/configurar-primeiro-usuario', { method: 'POST', body: JSON.stringify(dados) }),
  login: (usuario: string, senha: string) =>
    request<LoginResponse>('/api/auth/login', { method: 'POST', body: JSON.stringify({ usuario, senha }) }),
  logout: () => request('/api/auth/logout', { method: 'POST' }),
  me: () => request<Usuario>('/api/auth/me'),

  listarUsuarios: () => request<Usuario[]>('/api/usuarios'),
  criarUsuario: (dados: { nome: string; usuario: string; senha: string; perfil: string }) =>
    request<Usuario>('/api/usuarios', { method: 'POST', body: JSON.stringify(dados) }),
  editarUsuario: (usuario: Usuario) => request(`/api/usuarios/${usuario.id}`, { method: 'PUT', body: JSON.stringify(usuario) }),
  alterarSenhaUsuario: (id: number, senha: string) => request(`/api/usuarios/${id}/senha`, { method: 'PUT', body: JSON.stringify({ senha }) }),
  excluirUsuario: (id: number) => request(`/api/usuarios/${id}`, { method: 'DELETE' }),

  listarTalhoes: () => request<Talhao[]>('/api/talhoes'),
  criarTalhao: (talhao: Talhao) => request('/api/talhoes', { method: 'POST', body: JSON.stringify(talhao) }),
  editarTalhao: (talhao: Talhao) => request(`/api/talhoes/${talhao.codigo}`, { method: 'PUT', body: JSON.stringify(talhao) }),
  excluirTalhao: (codigo: number) => request(`/api/talhoes/${codigo}`, { method: 'DELETE' }),

  listarProducoes: () => request<Producao[]>('/api/producoes'),
  criarProducao: (producao: Omit<Producao, 'id' | 'nomeTalhao' | 'criadoEm'>) => request('/api/producoes', { method: 'POST', body: JSON.stringify(producao) }),
  editarProducao: (producao: Producao) => request(`/api/producoes/${producao.id}`, { method: 'PUT', body: JSON.stringify(producao) }),
  excluirProducao: (id: number) => request(`/api/producoes/${id}`, { method: 'DELETE' }),

  listarPragas: () => request<Praga[]>('/api/pragas'),
  criarPraga: (praga: Praga) => request('/api/pragas', { method: 'POST', body: JSON.stringify(praga) }),
  editarPraga: (praga: Praga) => request(`/api/pragas/${praga.codigo}`, { method: 'PUT', body: JSON.stringify(praga) }),
  excluirPraga: (codigo: number) => request(`/api/pragas/${codigo}`, { method: 'DELETE' }),
  listarOcorrencias: () => request<Ocorrencia[]>('/api/ocorrencias'),
  criarOcorrencia: (ocorrencia: Ocorrencia) => request('/api/ocorrencias', { method: 'POST', body: JSON.stringify(ocorrencia) }),
  editarOcorrencia: (ocorrencia: Ocorrencia) => request(`/api/ocorrencias/${ocorrencia.codigo}`, { method: 'PUT', body: JSON.stringify(ocorrencia) }),
  excluirOcorrencia: (codigo: number) => request(`/api/ocorrencias/${codigo}`, { method: 'DELETE' }),

  obterPrevisaoTalhao: (codigo: number) => request<PrevisaoMeteorologica>(`/api/clima/talhoes/${codigo}`),
  obterPrevisao: () => request<PrevisaoMeteorologica>('/api/clima/previsao'),

  listarRiscos: () => request<RiscoTalhao[]>('/api/riscos'),
  listarAlertas: () => request<Alerta[]>('/api/alertas'),
  listarAlertasNaoLidos: () => request<Alerta[]>('/api/alertas/nao-lidos'),
  alterarEstadoAlerta:(id:number,estado:string)=>request(`/api/alertas/${id}/estado`,{method:"PUT",body:JSON.stringify({estado})}),
  marcarAlertaLido: (id: number) => request(`/api/alertas/${id}/lido`, { method: 'PUT' }),
  marcarTodosAlertasLidos: () => request('/api/alertas/marcar-todos-lidos', { method: 'PUT' }),
  listarHistorico: () => request<Historico[]>('/api/historico'),

  dashboardResumo: () => request<DashboardResumo>('/api/dashboard/resumo'),
  dashboardEvolucao: () => request<PontoRisco[]>('/api/dashboard/risco-evolucao'),
  dashboardAlertas: () => request<Alerta[]>('/api/dashboard/alertas-recentes'),

  obterConfiguracoes: () => request<AppSettings>('/api/configuracoes'),
  salvarConfiguracoes: (settings: AppSettings) => request('/api/configuracoes', { method: 'PUT', body: JSON.stringify(settings) }),
  obterLocalizacao: (codigo?: number) => request<Localizacao>(codigo === undefined ? '/api/localizacao' : `/api/localizacao?talhao=${codigo}`),

  relatorioProducao: () => request<Producao[]>('/api/relatorios/producao'),
  relatorioClima: () => request('/api/relatorios/clima'),
  relatorioPragasClima: () => request('/api/relatorios/pragas-clima'),
  resumoPeriodo: (inicio: string, fim: string) => request(`/api/relatorios/resumo?inicio=${encodeURIComponent(inicio)}&fim=${encodeURIComponent(fim)}`),
  downloadCsv: () => download('/api/relatorios/download/csv', 'talhion_producoes.csv'),
  downloadTxt: () => download('/api/relatorios/download/txt', 'relatorio_fazenda.txt'),
}

export { API_URL }
