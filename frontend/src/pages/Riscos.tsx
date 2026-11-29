import { useEffect, useMemo, useState, type CSSProperties } from 'react'
import { api } from '../api/client'
import type { AppSettings, RiscoDiaPrevisto, RiscoTalhao } from '../types'
import { Card, EmptyState, ErrorBox, PageHeader, StatusBadge } from '../components/UI'

function tom(percentual: number) {
  return percentual >= 85 ? 'red' : percentual >= 60 ? 'red' : percentual >= 25 ? 'yellow' : 'green'
}

function nomeDia(data: string) {
  return new Date(`${data}T12:00:00`).toLocaleDateString('pt-BR', { weekday: 'short', day: '2-digit', month: '2-digit' })
}

function formatClassificacao(classificacao: string) {
  switch (classificacao.toUpperCase()) {
    case 'BAIXO': return 'Baixo'
    case 'MEDIO': return 'Médio'
    case 'ALTO': return 'Alto'
    case 'MUITO ALTO': return 'Muito alto'
    case 'INDISPONIVEL': return 'Sem previsão'
    default: return classificacao
  }
}

export default function Riscos() {
  const [riscos, setRiscos] = useState<RiscoTalhao[]>([])
  const [config, setConfig] = useState<AppSettings | null>(null)
  const [selecionado, setSelecionado] = useState<number | null>(null)
  const [erro, setErro] = useState('')

  useEffect(() => {
    Promise.all([api.listarRiscos(), api.obterConfiguracoes()])
      .then(([r, c]) => { setRiscos(r); setConfig(c); setSelecionado(r[0]?.codigoTalhao ?? null) })
      .catch((e: Error) => setErro(e.message))
  }, [])

  const validos = riscos.filter((r) => r.disponivel)
  const geral = validos.length ? Math.max(...validos.map((r) => r.percentual)) : 0
  const classificacao = !validos.length ? 'Sem previsão' : geral >= 85 ? 'Muito alto' : geral >= 60 ? 'Alto' : geral >= 25 ? 'Médio' : 'Baixo'
  const fatores = [
    ['Pragas', Math.round((config?.pesoPragas ?? 0.5) * 100)],
    ['Clima', Math.round((config?.pesoClima ?? 0.3) * 100)],
    ['Histórico', Math.round((config?.pesoHistorico ?? 0.2) * 100)],
  ] as const

  const riscoSelecionado = useMemo(() => riscos.find((r) => r.codigoTalhao === selecionado) ?? null, [riscos, selecionado])

  return (
    <>
      <PageHeader title="Análise de Risco" subtitle="Risco previsto com clima, histórico e pressão fitossanitária dos próximos 5 dias" />
      <ErrorBox message={erro} />

      <div className="risk-top-grid">
        <Card className="gauge-card">
          <div className="gauge" style={{ '--risk': `${Math.min(100, geral) * 1.8}deg` } as CSSProperties}>
            <div className="gauge-inner">
              <strong>{validos.length ? `${Math.round(geral)}%` : '—'}</strong>
              <span>Risco previsto</span>
              <b>{classificacao}</b>
            </div>
          </div>
          <small className="risk-caption">Maior índice disponível nos próximos 5 dias. Não é probabilidade de infestação.</small>
        </Card>

        <Card>
          <div className="section-title">Pesos do cálculo</div>
          {fatores.map(([label, value]) => (
            <div className="risk-factor" key={label}>
              <span>{label === 'Pragas' ? '✺' : label === 'Clima' ? '☁' : '▥'} {label}</span>
              <div className="progress"><i style={{ width: `${value}%` }} /></div>
              <strong>{value}%</strong>
            </div>
          ))}
          <div className="risk-formula-note">Quando não há ocorrência registrada, o sistema usa uma linha de base e dá maior peso ao componente climático até que o monitoramento seja enriquecido.</div>
        </Card>
      </div>

      <Card>
        <div className="section-title">Risco por Talhão — pior dia dos próximos 5 dias</div>
        <div className="risk-table">
          <div className="risk-row risk-head"><span>Talhão</span><span>Nome</span><span>Risco</span><span>Situação</span></div>
          {riscos.map((r) => {
            const p = Math.round(r.percentual)
            const tone = r.disponivel ? tom(p) : 'gray'
            return (
              <button
                type="button"
                className={`risk-row risk-select-row ${selecionado === r.codigoTalhao ? 'selected' : ''} ${r.disponivel ? '' : 'no-data'}`}
                key={r.codigoTalhao}
                onClick={() => setSelecionado(r.codigoTalhao)}
              >
                <span>T{String(r.codigoTalhao).padStart(2, '0')}</span>
                <span>{r.nomeTalhao}</span>
                <span className="risk-cell">
                  <strong>{r.disponivel ? `${p}%` : '—'}</strong>
                  <div className="progress"><i className={`bar-${tone}`} style={{ width: `${Math.max(0, p)}%` }} /></div>
                </span>
                <span><StatusBadge tone={tone as any}>{formatClassificacao(r.classificacao)}</StatusBadge></span>
              </button>
            )
          })}
          {!riscos.length && <EmptyState text="Sem riscos calculados." />}
        </div>
      </Card>

      <Card>
        <div className="risk-forecast-header">
          <div>
            <div className="section-title">Previsão de risco — 5 dias</div>
            <span>{riscoSelecionado ? `Talhão T${String(riscoSelecionado.codigoTalhao).padStart(2, '0')} • ${riscoSelecionado.nomeTalhao}` : 'Selecione um talhão'}</span>
          </div>
          {riscos.length > 1 && (
            <select value={selecionado ?? ''} onChange={(e) => setSelecionado(Number(e.target.value))}>
              {riscos.map((r) => <option key={r.codigoTalhao} value={r.codigoTalhao}>T{String(r.codigoTalhao).padStart(2, '0')} — {r.nomeTalhao}</option>)}
            </select>
          )}
        </div>

        {riscoSelecionado?.motivo && <p className="hint-text" style={{ marginTop: 0 }}>{riscoSelecionado.motivo}</p>}

        {riscoSelecionado?.previsao5Dias?.length ? (
          <div className="risk-forecast-days">
            {riscoSelecionado.previsao5Dias.map((d: RiscoDiaPrevisto) => (
              <div className="risk-forecast-day" key={d.data}>
                <div className="risk-day-title"><strong>{nomeDia(d.data)}</strong><StatusBadge tone={tom(d.percentual)}>{formatClassificacao(d.classificacao)}</StatusBadge></div>
                <div className="risk-day-percent">{Math.round(d.percentual)}%</div>
                <div className="risk-day-details">
                  <span>🌡 {d.temperaturaMinima.toFixed(0)}° a {d.temperaturaMaxima.toFixed(0)}°</span>
                  <span>💧 {d.umidadeMinima.toFixed(0)}% a {d.umidadeMaxima.toFixed(0)}%</span>
                  <span>☂ Chuva {d.probabilidadePrecipitacao.toFixed(0)}%</span>
                  <span>Clima: T{d.riscoTemperatura} / U{d.riscoUmidade}</span>
                </div>
              </div>
            ))}
          </div>
        ) : (
          <EmptyState text={riscoSelecionado?.motivo || 'Não há previsão de risco disponível.'} />
        )}
      </Card>
    </>
  )
}
