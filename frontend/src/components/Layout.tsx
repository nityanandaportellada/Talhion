import { useEffect, useRef, useState, type ReactNode } from 'react'
import { api } from '../api/client'
import type { Alerta, Usuario } from '../types'

export type PageKey = 'dashboard' | 'talhoes' | 'producoes' | 'pragas' | 'ocorrencias' | 'clima' | 'riscos' | 'relatorios' | 'configuracoes' | 'gestao'

type Props = {
  page: PageKey
  onNavigate: (page: PageKey) => void
  propriedade: string
  usuario: Usuario
  onLogout: () => void
  children: ReactNode
}

const items: Array<{ key: PageKey; label: string; icon: string }> = [
  { key: 'dashboard', label: 'Dashboard', icon: '⌂' },
  { key: 'talhoes', label: 'Talhões', icon: '▦' },
  { key: 'producoes', label: 'Produções', icon: '⌁' },
  { key: 'pragas', label: 'Pragas', icon: '✺' },
  { key: 'ocorrencias', label: 'Ocorrências', icon: '!' },
  { key: 'clima', label: 'Clima', icon: '☁' },
  { key: 'riscos', label: 'Risco', icon: '△' },
  { key: 'relatorios', label: 'Relatórios', icon: '▤' },
  { key: 'gestao', label: 'Gestão agrícola', icon: '▧' },
  { key: 'configuracoes', label: 'Configurações', icon: '⚙' },
]

export default function Layout({ page, onNavigate, propriedade, usuario, onLogout, children }: Props) {
  const [alertas, setAlertas] = useState<Alerta[]>([])
  const [aberto, setAberto] = useState(false)
  const painelRef = useRef<HTMLDivElement | null>(null)

  async function carregarAlertas() {
    try { setAlertas(await api.listarAlertasNaoLidos()) } catch { /* dashboard continua disponivel */ }
  }

  useEffect(() => {
    void carregarAlertas()
    const timer = window.setInterval(() => void carregarAlertas(), 60000)
    return () => window.clearInterval(timer)
  }, [])

  useEffect(() => {
    const fechar = (e: MouseEvent) => {
      if (painelRef.current && !painelRef.current.contains(e.target as Node)) setAberto(false)
    }
    document.addEventListener('mousedown', fechar)
    return () => document.removeEventListener('mousedown', fechar)
  }, [])

  async function marcarLido(id: number) {
    try { await api.marcarAlertaLido(id); await carregarAlertas() } catch { /* mantem estado atual */ }
  }

  async function marcarTodos() {
    try { await api.marcarTodosAlertasLidos(); await carregarAlertas() } catch { /* mantem estado atual */ }
  }

  return (
    <div className="app-shell">
      <aside className="sidebar">
        <div className="brand">
          <div className="brand-mark">◒</div>
          <div><div className="brand-name">Talhion</div><div className="brand-subtitle">Gestão Agrícola Inteligente</div></div>
        </div>
        <nav className="nav-list">
          {items.map((item) => (
            <button className={`nav-item ${page === item.key ? 'active' : ''}`} key={item.key} onClick={() => onNavigate(item.key)}>
              <span className="nav-icon">{item.icon}</span><span>{item.label}</span>
            </button>
          ))}
          <button className="nav-item logout-nav" onClick={onLogout}><span className="nav-icon">↪</span><span>Sair</span></button>
        </nav>
        <div className="sidebar-footer"><div className="field-lines" /><span>Talhion v0.7.1</span></div>
      </aside>

      <main className="main-area">
        <div className="top-strip">
          <div className="top-strip-bg" />
          <div className="top-actions">
            <div className="notification-wrap" ref={painelRef}>
              <button className="icon-button notification-button" title="Alertas" onClick={() => setAberto(!aberto)}>
                ♢
                {alertas.length > 0 && <span className="notification-count">{alertas.length > 99 ? '99+' : alertas.length}</span>}
              </button>
              {aberto && <div className="notification-panel">
                <div className="notification-header"><strong>Alertas</strong><button onClick={marcarTodos} disabled={!alertas.length}>Marcar todos como lidos</button></div>
                <div className="notification-list">
                  {alertas.slice(0,8).map((a) => <button className="notification-item" key={a.id} onClick={() => marcarLido(a.id)}>
                    <span className={`notification-dot ${a.severidade.toLowerCase()}`} />
                    <span><strong>{a.titulo}</strong><small>{a.mensagem}</small></span>
                  </button>)}
                  {!alertas.length && <div className="notification-empty">Nenhum alerta não lido.</div>}
                </div>
              </div>}
            </div>
            <div className="user-chip">
              <div className="avatar">{usuario.nome.slice(0,1).toUpperCase()}</div>
              <div><div className="user-role">{usuario.perfil}</div><div className="user-property">{propriedade}</div></div><span>⌄</span>
            </div>
          </div>
        </div>
        <div className="content-wrap">{children}</div>
      </main>
    </div>
  )
}
