import { useEffect, useMemo, useState } from 'react'
import { api } from '../api/client'
import type { Alerta, DashboardResumo, Ocorrencia, PontoRisco, RiscoTalhao, Producao } from '../types'
import { Card, EmptyState, ErrorBox, Kpi, PageHeader, StatusBadge } from '../components/UI'

function toneFromPercent(percentual: number) {
  if (percentual >= 85) return 'red' as const
  if (percentual >= 60) return 'red' as const
  if (percentual >= 25) return 'yellow' as const
  return 'green' as const
}

function formatClassificacao(classificacao?: string) {
  switch ((classificacao ?? '').toUpperCase()) {
    case 'BAIXO': return 'Baixo'
    case 'MEDIO': return 'Médio'
    case 'ALTO': return 'Alto'
    case 'MUITO ALTO': return 'Muito alto'
    case 'INDISPONIVEL': return 'Sem previsão'
    default: return classificacao || '—'
  }
}

function formatDate(data?: string) {
  if (!data) return 'Data não informada'
  return new Date(`${data}T12:00:00`).toLocaleDateString('pt-BR')
}

export default function Dashboard() {
  const [resumo, setResumo] = useState<DashboardResumo | null>(null)
  const [evolucao, setEvolucao] = useState<PontoRisco[]>([])
  const [alertas, setAlertas] = useState<Alerta[]>([])
  const [ocorrencias, setOcorrencias] = useState<Ocorrencia[]>([])
  const [riscos, setRiscos] = useState<RiscoTalhao[]>([])
  const [producoes, setProducoes] = useState<Producao[]>([])
  const [filtro, setFiltro] = useState('')
  const [erro, setErro] = useState('')

  useEffect(() => {
    const falha = (e: Error) => setErro(e.message)
    api.dashboardResumo().then(setResumo).catch(falha)
    api.dashboardEvolucao().then(setEvolucao).catch(falha)
    api.dashboardAlertas().then(setAlertas).catch(falha)
    api.listarOcorrencias().then(setOcorrencias).catch(falha)
    api.listarRiscos().then(setRiscos).catch(falha)
    api.listarProducoes().then(setProducoes).catch(falha)
  }, [])

  const chart = useMemo(() => {
    if (!evolucao.length) return ''
    const max = Math.max(1, evolucao.length - 1)
    return evolucao
      .map((p, i) => `${72 + (i / max) * 516},${220 - Math.max(0, Math.min(100, p.percentual)) * 1.8}`)
      .join(' ')
  }, [evolucao])

  const culturaPorTalhao = useMemo(() => {
    const mapa = new Map<number, string[]>()
    for (const p of producoes.filter((item) => item.status === 'EM_ANDAMENTO')) {
      const atual = mapa.get(p.codigoTalhao) ?? []
      if (!atual.includes(p.cultura)) atual.push(p.cultura)
      mapa.set(p.codigoTalhao, atual)
    }
    return mapa
  }, [producoes])

  const prioridades = useMemo(() => {
    const termo = filtro.trim().toLowerCase()
    return [...riscos]
      .filter((r) => r.disponivel)
      .filter((r) => {
        const culturas = (culturaPorTalhao.get(r.codigoTalhao) ?? []).join(' ')
        return `${r.nomeTalhao} ${culturas}`.toLowerCase().includes(termo)
      })
      .sort((a, b) => b.percentual - a.percentual)
      .slice(0, 6)
  }, [riscos, culturaPorTalhao, filtro])

  const proximasColheitas = useMemo(() => {
    const hoje = new Date().toLocaleDateString('sv-SE')
    return producoes
      .filter((p) => p.status === 'EM_ANDAMENTO' && p.dataColheitaPrevista && p.dataColheitaPrevista >= hoje)
      .sort((a, b) => a.dataColheitaPrevista.localeCompare(b.dataColheitaPrevista))
      .slice(0, 5)
  }, [producoes])

  return (
    <>
      <PageHeader title="Dashboard" subtitle="Visão geral da sua produção" />
      <ErrorBox message={erro} />

      <div className="kpi-grid">
        <Kpi icon="⌁" title="Produções ativas" value={String(resumo?.producoesAtivas ?? 0)} detail="em andamento" />
        <Kpi icon="✺" title="Alertas de Pragas" value={String(resumo?.alertasPragas ?? 0)} detail="não lidos" tone="red" />
        <Kpi
          icon="☁"
          title="Clima"
          value={resumo?.possuiClima ? `${resumo.temperaturaAtual.toFixed(0)} °C` : '—'}
          detail={resumo?.possuiClima ? `${resumo.umidadeAtual.toFixed(0)}% umidade` : 'configure a localização'}
          tone="blue"
        />
        <Kpi
          icon="△"
          title="Risco previsto"
          value={resumo?.riscoClassificacao ? formatClassificacao(resumo.riscoClassificacao) : '—'}
          detail={resumo?.riscoClassificacao === 'INDISPONIVEL' ? 'Sem dados suficientes' : `${Math.round(resumo?.riscoPercentual ?? 0)}% • maior índice em 5 dias`}
          tone="amber"
        />
      </div>

      <div className="kpi-grid">
        <Kpi icon="▦" title="Talhões" value={String(resumo?.talhoesTotal ?? '—')} detail={`${resumo?.areaTotal ?? '—'} ha totais`} />
        <Kpi icon="⌁" title="Área cultivada" value={`${resumo?.areaCultivada ?? '—'} ha`} detail="Produções em andamento" />
        <Kpi icon="△" title="Risco alto ou muito alto" value={String(resumo?.talhoesRiscoAlto ?? '—')} detail="Talhões prioritários" tone="red" />
        <Kpi icon="?" title="Sem previsão" value={String(resumo?.talhoesSemRisco ?? '—')} detail="Talhões sem clima suficiente" tone="amber" />
      </div>

      <div className="dashboard-side-grid">
        <Card>
          <div className="section-title-row">
            <div className="section-title">Talhões prioritários</div>
            <input
              className="compact-search"
              value={filtro}
              placeholder="Filtrar por talhão ou cultura"
              onChange={(e) => setFiltro(e.target.value)}
            />
          </div>
          <div className="quick-list">
            {prioridades.map((r) => {
              const culturas = culturaPorTalhao.get(r.codigoTalhao) ?? []
              return (
                <div className="priority-row" key={r.codigoTalhao}>
                  <div className="priority-main">
                    <strong>{r.nomeTalhao}</strong>
                    <span>{culturas.length ? culturas.join(' • ') : 'Sem produção ativa'}</span>
                  </div>
                  <div className="priority-side">
                    <strong>{r.percentual.toFixed(1)}%</strong>
                    <StatusBadge tone={toneFromPercent(r.percentual)}>{formatClassificacao(r.classificacao)}</StatusBadge>
                  </div>
                </div>
              )
            })}
            {!prioridades.length && <EmptyState text="Nenhum talhão prioritário encontrado para o filtro informado." />}
          </div>
          <p className="hint-text">O painel lista os talhões com maior índice previsto nos próximos 5 dias.</p>
        </Card>

        <Card>
          <div className="section-title">Próximas colheitas</div>
          <div className="quick-list">
            {proximasColheitas.map((p) => (
              <div className="priority-row" key={p.id}>
                <div className="priority-main">
                  <strong>{p.cultura}</strong>
                  <span>{p.nomeTalhao}</span>
                </div>
                <div className="priority-side align-right">
                  <strong>{formatDate(p.dataColheitaPrevista)}</strong>
                  <span className="quick-muted">Prevista</span>
                </div>
              </div>
            ))}
            {!proximasColheitas.length && <EmptyState text="Nenhuma colheita prevista nas produções em andamento." />}
          </div>
          <p className="hint-text">Índice heurístico: apoio à priorização, não probabilidade estatística de infestação.</p>
        </Card>
      </div>

      <div className="dashboard-grid">
        <Card className="dashboard-chart">
          <div className="section-title">Maior risco previsto — próximos 5 dias</div>
          {evolucao.length ? (
            <>
              <svg viewBox="0 0 640 270" className="line-chart" role="img" aria-label="Índice de risco percentual por dia, de zero a cem por cento">
                {[0, 25, 60, 85, 100].map((v) => (
                  <g key={v}>
                    <line x1="72" x2="608" y1={220 - v * 1.8} y2={220 - v * 1.8} stroke="#dfe3da" />
                    <text x="62" y={224 - v * 1.8} textAnchor="end" fontSize="13" fill="currentColor">{v}%</text>
                  </g>
                ))}
                <line x1="72" x2="72" y1="40" y2="220" stroke="#aeb7a7" />
                <polyline points={chart} fill="none" stroke="#22933b" strokeWidth="3" strokeLinejoin="round" strokeLinecap="round" />
                {evolucao.map((p, i) => {
                  const x = 72 + (i / Math.max(1, evolucao.length - 1)) * 516
                  const y = 220 - Math.max(0, Math.min(100, p.percentual)) * 1.8
                  return (
                    <g key={p.data}>
                      <circle cx={x} cy={y} r="4" fill="#22933b">
                        <title>{p.data}: {p.percentual.toFixed(1)}%</title>
                      </circle>
                      <text x={x} y={y - 10} textAnchor="middle" fontSize="13" fill="currentColor">{p.percentual.toFixed(1)}%</text>
                      <text x={x} y="242" textAnchor="middle" fontSize="13" fill="currentColor">{p.data.slice(8, 10)}/{p.data.slice(5, 7)}</text>
                    </g>
                  )
                })}
              </svg>
              <p style={{ fontSize: '0.85rem' }}>
                Baixo: abaixo de 25% · Médio: 25% a menos de 60% · Alto: 60% a menos de 85% · Muito alto: 85% a 100%.
              </p>
            </>
          ) : (
            <EmptyState text="Dados insuficientes para calcular a previsão de risco." />
          )}
        </Card>

        <Card>
          <div className="section-title">Alertas recentes</div>
          <div className="alert-list">
            {alertas.map((a) => (
              <div className="alert-row" key={a.id}>
                <div className={`alert-symbol ${['ALTO', 'CRITICO'].includes(a.severidade) ? 'danger' : 'warning'}`}>!</div>
                <div>
                  <strong>{a.titulo}</strong>
                  <span>{a.mensagem}</span>
                </div>
              </div>
            ))}
            {!alertas.length && <EmptyState text="Nenhum alerta ativo." />}
          </div>
        </Card>
      </div>

      <Card className="recent-card">
        <div className="section-title">Ocorrências recentes</div>
        <div className="simple-table">
          <div className="simple-row simple-head"><span>Ocorrência</span><span>Talhão</span><span>Incidência</span></div>
          {ocorrencias.slice(-4).reverse().map((o) => (
            <div className="simple-row" key={o.codigo}>
              <span>#{String(o.codigo).padStart(3, '0')}</span>
              <span>T-{String(o.codigoTalhao).padStart(2, '0')}</span>
              <span>
                <StatusBadge tone={o.incidenciaPercentual >= 60 ? 'red' : o.incidenciaPercentual >= 25 ? 'yellow' : 'green'}>
                  {o.incidenciaPercentual ? `${o.incidenciaPercentual.toFixed(0)}%` : `Nível ${o.nivelInfestacao}`}
                </StatusBadge>
              </span>
            </div>
          ))}
        </div>
      </Card>
    </>
  )
}
