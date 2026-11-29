import { useEffect, useState, type ChangeEvent, type FormEvent } from 'react'
import { api, salvarToken } from '../api/client'
import type { Usuario } from '../types'

export default function Login({ onLogin }: { onLogin: (usuario: Usuario) => void }) {
  const [configurado, setConfigurado] = useState<boolean | null>(null)
  const [nome, setNome] = useState('')
  const [usuario, setUsuario] = useState(localStorage.getItem('talhion.usuario') ?? '')
  const [senha, setSenha] = useState('')
  const [confirmacao, setConfirmacao] = useState('')
  const [lembrar, setLembrar] = useState(Boolean(localStorage.getItem('talhion.usuario')))
  const [erro, setErro] = useState('')
  const [processando, setProcessando] = useState(false)

  useEffect(() => {
    api.authStatus().then((s) => setConfigurado(s.configurado)).catch((e: Error) => setErro(e.message))
  }, [])

  async function submit(event: FormEvent) {
    event.preventDefault()
    setErro('')
    setProcessando(true)

    try {
      if (!configurado) {
        if (!nome.trim() || !usuario.trim() || senha.length < 8) throw new Error('Informe nome, usuário e uma senha com pelo menos 8 caracteres.')
        if (senha !== confirmacao) throw new Error('A confirmação da senha não confere.')
        await api.configurarPrimeiroUsuario({ nome, usuario, senha })
        setConfigurado(true)
      }

      const login = await api.login(usuario, senha)
      salvarToken(login.token, lembrar)

      if (lembrar) localStorage.setItem('talhion.usuario', usuario)
      else localStorage.removeItem('talhion.usuario')

      onLogin(login.usuario)
    } catch (e) {
      setErro((e as Error).message)
    } finally {
      setProcessando(false)
    }
  }

  return (
    <div className="login-screen">
      <div className="login-brand">
        <div className="login-logo">◒</div>
        <div className="login-title">Talhion</div>
        <div className="login-subtitle">Gestão Agrícola Inteligente</div>
      </div>

      <form className="login-card" onSubmit={submit}>
        <h1>{configurado === false ? 'Configurar primeiro acesso' : 'Acessar o Sistema'}</h1>
        {configurado === false && (
          <label>
            Nome do administrador
            <input value={nome} onChange={(e: ChangeEvent<HTMLInputElement>) => setNome(e.target.value)} placeholder="Nome completo" />
          </label>
        )}
        <label>
          Usuário
          <input value={usuario} onChange={(e: ChangeEvent<HTMLInputElement>) => setUsuario(e.target.value)} placeholder="Usuário" />
        </label>
        <label>
          Senha
          <input type="password" value={senha} onChange={(e: ChangeEvent<HTMLInputElement>) => setSenha(e.target.value)} placeholder="Senha" />
        </label>
        {configurado === false && (
          <label>
            Confirmar senha
            <input type="password" value={confirmacao} onChange={(e: ChangeEvent<HTMLInputElement>) => setConfirmacao(e.target.value)} placeholder="Repita a senha" />
          </label>
        )}
        <label className="remember-row">
          <input type="checkbox" checked={lembrar} onChange={(e: ChangeEvent<HTMLInputElement>) => setLembrar(e.target.checked)} />
          Lembrar meu acesso
        </label>
        {erro && <div className="login-error">{erro}</div>}
        <button className="primary-button" type="submit" disabled={processando || configurado === null}>
          {processando ? 'Processando...' : configurado === false ? 'Criar administrador e entrar' : 'Entrar'}
        </button>
        {configurado !== false && <div className="login-note">Recuperação de senha é feita por um administrador local na tela Configurações → Usuários.</div>}
      </form>
    </div>
  )
}
