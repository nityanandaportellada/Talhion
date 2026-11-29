export default function Splash() {
  return (
    <div className="splash-screen">
      <div className="splash-overlay" />
      <div className="splash-leaf">⌁</div>
      <h1>Talhion</h1>
      <h2>Gestão Agrícola Inteligente</h2>
      <p>Pragas • Clima • Risco • Produção</p>
      <div className="loader"><span /></div>
      <div className="loader-text">Carregando o sistema...</div>
      <div className="splash-version">v0.7.1</div>
    </div>
  )
}
