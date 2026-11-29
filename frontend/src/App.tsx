import { useEffect, useState, type ReactElement } from 'react'
import Layout, { type PageKey } from './components/Layout'
import Dashboard from './pages/Dashboard'
import Gestao from './pages/Gestao'
import Talhoes from './pages/Talhoes'
import Producoes from './pages/Producoes'
import Pragas from './pages/Pragas'
import Ocorrencias from './pages/Ocorrencias'
import Clima from './pages/Clima'
import Riscos from './pages/Riscos'
import Relatorios from './pages/Relatorios'
import Configuracoes from './pages/Configuracoes'
import Login from './pages/Login'
import Splash from './pages/Splash'
import { api, limparToken } from './api/client'
import type { AppSettings, Usuario } from './types'

const defaults: AppSettings = {
  nomePropriedade: 'Fazenda Talhion', unidadeArea: 'Hectares (ha)', idioma: 'Português (Brasil)',
  alertasPragas: true, alertasClima: true, alertasRisco: true, relatoriosAutomaticos: false,
  latitude: 0, longitude: 0, pesoPragas: 0.5, pesoClima: 0.3, pesoHistorico: 0.2,
  localizacaoConfigurada: false,
}

export default function App() {
  const [booting, setBooting] = useState(true)
  const [usuario, setUsuario] = useState<Usuario | null>(null)
  const [page, setPage] = useState<PageKey>('dashboard')
  const [settings, setSettings] = useState<AppSettings>(defaults)

  useEffect(() => {
    const iniciar = async () => {
      try {
        const atual = await api.me()
        setUsuario(atual)
        const config = await api.obterConfiguracoes()
        setSettings(config)
      } catch {
        limparToken(); setUsuario(null)
      } finally { setTimeout(() => setBooting(false), 500) }
    }
    void iniciar()
  }, [])

  async function logout() {
    try { await api.logout() } catch { /* sessao pode ter expirado */ }
    limparToken(); setUsuario(null)
  }

  if (booting) return <Splash />
  if (!usuario) return <Login onLogin={setUsuario} />

  const pages: Record<PageKey, ReactElement> = {
    dashboard: <Dashboard />,
    gestao: <Gestao usuario={usuario} />,
    talhoes: <Talhoes />,
    producoes: <Producoes />,
    pragas: <Pragas onNavigateOcorrencias={() => setPage('ocorrencias')} />,
    ocorrencias: <Ocorrencias />,
    clima: <Clima onNavigateConfiguracoes={() => setPage('configuracoes')} />,
    riscos: <Riscos />,
    relatorios: <Relatorios />,
    configuracoes: <Configuracoes usuarioAtual={usuario} onSettings={setSettings} />,
  }

  return <Layout page={page} onNavigate={setPage} propriedade={settings.nomePropriedade} usuario={usuario} onLogout={logout}>{pages[page]}</Layout>
}
