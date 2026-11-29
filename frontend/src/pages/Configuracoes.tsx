import { useEffect, useState, type ChangeEvent } from 'react'
import { api, API_URL } from '../api/client'
import type { AppSettings, Localizacao, Usuario } from '../types'
import { unidadesArea } from '../utils/area'
import { Card, ErrorBox, PageHeader, StatusBadge } from '../components/UI'

const defaults: AppSettings = {
  nomePropriedade: 'Fazenda Talhion', unidadeArea: 'Hectares (ha)', idioma: 'Português (Brasil)',
  alertasPragas: true, alertasClima: true, alertasRisco: true, relatoriosAutomaticos: false,
  latitude: 0, longitude: 0, pesoPragas: 0.5, pesoClima: 0.3, pesoHistorico: 0.2, localizacaoConfigurada: false,
}

type Aba = 'geral' | 'usuarios' | 'alertas' | 'integracoes'

export default function Configuracoes({ usuarioAtual, onSettings }: { usuarioAtual: Usuario; onSettings: (settings: AppSettings) => void }) {
  const [aba, setAba] = useState<Aba>('geral')
  const [settings, setSettings] = useState<AppSettings>(defaults)
  const [usuarios, setUsuarios] = useState<Usuario[]>([])
  const [novo, setNovo] = useState({ nome: '', usuario: '', senha: '', perfil: 'PRODUTOR' })
  const [salvo, setSalvo] = useState(false)
  const [erro, setErro] = useState('')
  const [localizacao, setLocalizacao] = useState<Localizacao | null>(null)
  const [localizacaoErro, setLocalizacaoErro] = useState('')

  const carregarUsuarios = () => usuarioAtual.perfil === 'ADMIN' ? api.listarUsuarios().then(setUsuarios).catch((e: Error) => setErro(e.message)) : Promise.resolve()

  useEffect(() => {
    api.obterConfiguracoes().then(async (c) => {
      setSettings(c)
      onSettings(c)
      if (c.localizacaoConfigurada) {
        try { setLocalizacao(await api.obterLocalizacao()) } catch (e) { setLocalizacaoErro((e as Error).message) }
      }
    }).catch((e: Error) => setErro(e.message))
    void carregarUsuarios()
  }, [])

  async function salvar() {
    setErro('')
    setLocalizacaoErro('')
    try {
      await api.salvarConfiguracoes(settings)
      const atualizadas = await api.obterConfiguracoes()
      setSettings(atualizadas)
      onSettings(atualizadas)
      if (atualizadas.localizacaoConfigurada) {
        try { setLocalizacao(await api.obterLocalizacao()) } catch (e) { setLocalizacao(null); setLocalizacaoErro((e as Error).message) }
      } else {
        setLocalizacao(null)
      }
      setSalvo(true)
      setTimeout(() => setSalvo(false), 2000)
    } catch (e) { setErro((e as Error).message) }
  }

  async function criarUsuario() {
    try {
      await api.criarUsuario(novo)
      setNovo({ nome: '', usuario: '', senha: '', perfil: 'PRODUTOR' })
      await carregarUsuarios()
    } catch (e) { setErro((e as Error).message) }
  }

  async function alternarUsuario(u: Usuario) {
    try { await api.editarUsuario({ ...u, ativo: !u.ativo }); await carregarUsuarios() } catch (e) { setErro((e as Error).message) }
  }

  async function redefinirSenha(u: Usuario) {
    const senha = prompt(`Nova senha para ${u.nome} (mínimo 8 caracteres):`)
    if (!senha) return
    try { await api.alterarSenhaUsuario(u.id, senha); alert('Senha atualizada.') } catch (e) { setErro((e as Error).message) }
  }

  return (
    <>
      <PageHeader title="Configurações" subtitle="Ajuste as preferências do sistema" />
      <ErrorBox message={erro} />
      {salvo && <div className="success-box">Configurações salvas no backend.</div>}
      <div className="settings-tabs">
        <button className={aba==='geral'?'selected':''} onClick={()=>setAba('geral')}>⚙ Geral</button>
        <button className={aba==='usuarios'?'selected':''} onClick={()=>setAba('usuarios')}>♙ Usuários</button>
        <button className={aba==='alertas'?'selected':''} onClick={()=>setAba('alertas')}>♢ Alertas</button>
        <button className={aba==='integracoes'?'selected':''} onClick={()=>setAba('integracoes')}>▦ Integrações</button>
      </div>

      {aba === 'geral' && <div className="settings-grid">
        <Card><div className="section-title">Informações da Propriedade</div><div className="settings-form">
          <label>Nome da Propriedade<input value={settings.nomePropriedade} onChange={(e)=>setSettings({...settings,nomePropriedade:e.target.value})}/></label>
          <label>Unidade de Área<select value={settings.unidadeArea} onChange={(e)=>setSettings({...settings,unidadeArea:e.target.value})}>{unidadesArea.map((u)=><option key={u} value={u}>{u}</option>)}</select></label>
          <label>Idioma<select value={settings.idioma} onChange={(e)=>setSettings({...settings,idioma:e.target.value})}><option>Português (Brasil)</option></select></label>
        </div></Card>
        <Card><div className="section-title">Localização e Risco</div><div className="settings-form">
          <label>Latitude<input type="number" step="0.000001" value={settings.latitude} onChange={(e)=>setSettings({...settings,latitude:Number(e.target.value)})}/></label>
          <label>Longitude<input type="number" step="0.000001" value={settings.longitude} onChange={(e)=>setSettings({...settings,longitude:Number(e.target.value)})}/></label>
          <div className="location-preview">
            <span>Localização identificada</span>
            {localizacao ? <><strong>{localizacao.cidade}{localizacao.estado ? ` - ${localizacao.estado}` : ''}</strong><small>{localizacao.pais}</small></> : <strong>{localizacaoErro || 'Salve as coordenadas para identificar a cidade.'}</strong>}
          </div>
          <div className="mapping-note">Latitude e longitude definem o ponto consultado na previsão meteorológica de 5 dias e, por consequência, o componente climático do risco.</div>
          <label>Peso Pragas<input type="number" step="0.01" min="0" max="1" value={settings.pesoPragas} onChange={(e)=>setSettings({...settings,pesoPragas:Number(e.target.value)})}/></label>
          <label>Peso Clima<input type="number" step="0.01" min="0" max="1" value={settings.pesoClima} onChange={(e)=>setSettings({...settings,pesoClima:Number(e.target.value)})}/></label>
          <label>Peso Histórico<input type="number" step="0.01" min="0" max="1" value={settings.pesoHistorico} onChange={(e)=>setSettings({...settings,pesoHistorico:Number(e.target.value)})}/></label>
        </div></Card>
      </div>}

      {aba === 'alertas' && <Card><div className="section-title">Notificações</div>
        <Toggle label="Alertas de Pragas" value={settings.alertasPragas} onChange={(v)=>setSettings({...settings,alertasPragas:v})}/>
        <Toggle label="Alertas de Clima" value={settings.alertasClima} onChange={(v)=>setSettings({...settings,alertasClima:v})}/>
        <Toggle label="Alertas de Risco" value={settings.alertasRisco} onChange={(v)=>setSettings({...settings,alertasRisco:v})}/>
        <Toggle label="Relatórios Automáticos" value={settings.relatoriosAutomaticos} onChange={(v)=>setSettings({...settings,relatoriosAutomaticos:v})}/>
      </Card>}

      {aba === 'usuarios' && <Card>
        <div className="section-title">Usuários Locais</div>
        {usuarioAtual.perfil !== 'ADMIN' ? <div className="mapping-note">Somente administradores podem gerenciar usuários.</div> : <>
          <div className="user-create-grid">
            <input placeholder="Nome" value={novo.nome} onChange={(e)=>setNovo({...novo,nome:e.target.value})}/>
            <input placeholder="Usuário" value={novo.usuario} onChange={(e)=>setNovo({...novo,usuario:e.target.value})}/>
            <input type="password" placeholder="Senha" value={novo.senha} onChange={(e)=>setNovo({...novo,senha:e.target.value})}/>
            <select value={novo.perfil} onChange={(e: ChangeEvent<HTMLSelectElement>)=>setNovo({...novo,perfil:e.target.value})}><option value="PRODUTOR">Produtor</option><option value="ADMIN">Administrador</option><option value="AGRONOMO">Agrônomo</option><option value="OPERADOR">Operador</option></select>
            <button className="primary-button compact" onClick={criarUsuario}>Adicionar</button>
          </div>
          <div className="simple-table user-table">
            <div className="simple-row simple-head"><span>Nome / Usuário</span><span>Perfil</span><span>Status / Ações</span></div>
            {usuarios.map((u)=><div className="simple-row" key={u.id}><span><strong>{u.nome}</strong><br/><small>{u.usuario}</small></span><span>{u.perfil}</span><span className="user-actions"><StatusBadge tone={u.ativo?'green':'gray'}>{u.ativo?'Ativo':'Inativo'}</StatusBadge><button onClick={()=>alternarUsuario(u)}>{u.ativo?'Desativar':'Ativar'}</button><button onClick={()=>redefinirSenha(u)}>Senha</button></span></div>)}
          </div>
        </>}
      </Card>}

      {aba === 'integracoes' && <Card><div className="section-title">Integrações Locais</div><div className="settings-form"><label>Endereço da API<input value={API_URL} readOnly/></label><div className="mapping-note">Previsão integrada com Open-Meteo. O backend consulta automaticamente 5 dias usando a latitude e longitude salvas em Geral. Não é necessária chave de API.</div></div></Card>}

      {(aba === 'geral' || aba === 'alertas') && <div className="settings-save"><button className="primary-button" onClick={salvar}>Salvar Alterações</button></div>}
    </>
  )
}

function Toggle({label,value,onChange}:{label:string;value:boolean;onChange:(v:boolean)=>void}){
  return <div className="toggle-row"><span>{label}</span><button className={`toggle ${value?'on':''}`} onClick={()=>onChange(!value)}><i/></button></div>
}
