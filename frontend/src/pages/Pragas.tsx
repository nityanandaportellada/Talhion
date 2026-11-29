import { useEffect, useMemo, useState, type ChangeEvent, type FormEvent } from 'react'
import { api } from '../api/client'
import type { Praga } from '../types'
import { Card, EmptyState, ErrorBox, PageHeader, StatusBadge } from '../components/UI'

const vazio: Praga = { codigo: 0, nome: '', descricao: '', nivelRisco: 1, imagem: '', imagemCredito: '' }

export default function Pragas({ onNavigateOcorrencias }: { onNavigateOcorrencias: () => void }) {
  const [pragas, setPragas] = useState<Praga[]>([])
  const [busca, setBusca] = useState('')
  const [erro, setErro] = useState('')
  const [mensagem, setMensagem] = useState('')
  const [modal, setModal] = useState(false)
  const [editando, setEditando] = useState(false)
  const [form, setForm] = useState<Praga>(vazio)
  const [lendoFoto, setLendoFoto] = useState(false)
  const [erroFoto, setErroFoto] = useState('')

  const carregar = async () => { try { setPragas(await api.listarPragas()) } catch (e) { setErro((e as Error).message) } }
  useEffect(() => { void carregar() }, [])

  const filtradas = useMemo(() => pragas.filter((p) => `${p.codigo} ${p.nome} ${p.descricao}`.toLowerCase().includes(busca.toLowerCase())), [pragas, busca])

  function nova() { setForm(vazio); setEditando(false); setModal(true); setMensagem(''); setErroFoto('') }
  function editar(p: Praga) { setForm(p); setEditando(true); setModal(true); setMensagem(''); setErroFoto('') }

  async function selecionarFoto(file?: File) {
    if (!file) return
    setErroFoto('')
    if (!['image/jpeg', 'image/png', 'image/webp'].includes(file.type) || file.size > 2 * 1024 * 1024) {
      setErroFoto('Selecione uma foto JPEG, PNG ou WebP de até 2 MiB.')
      return
    }
    setLendoFoto(true)
    try {
      const data = await new Promise<string>((resolve, reject) => {
        const reader = new FileReader()
        reader.onload = () => resolve(String(reader.result))
        reader.onerror = reject
        reader.readAsDataURL(file)
      })
      const img = new Image()
      img.src = data
      await img.decode()
      setForm((f) => ({ ...f, imagem: data, imagemCredito: '' }))
    } catch {
      setErroFoto('Não foi possível abrir a imagem selecionada.')
    } finally {
      setLendoFoto(false)
    }
  }

  async function salvar(e: FormEvent) {
    e.preventDefault()
    if (lendoFoto) return
    setErro('')
    try {
      if (editando) await api.editarPraga(form)
      else await api.criarPraga(form)
      setMensagem(editando ? 'Praga atualizada com sucesso.' : 'Praga cadastrada com sucesso.')
      setModal(false)
      await carregar()
    } catch (e) {
      setErro((e as Error).message)
    }
  }

  async function excluir(codigo: number) {
    if (!confirm('Excluir esta praga? A exclusão será impedida se existirem ocorrências vinculadas.')) return
    try {
      await api.excluirPraga(codigo)
      setMensagem('Praga excluída com sucesso.')
      await carregar()
    } catch (e) {
      setErro((e as Error).message)
    }
  }

  const tom = (n: number) => n >= 4 ? 'red' : n >= 3 ? 'yellow' : n === 2 ? 'gray' : 'green'

  return (
    <>
      <PageHeader title="Pragas" subtitle="Cadastre e mantenha o catálogo de pragas da propriedade" />
      <ErrorBox message={erro} />
      {mensagem && <div className="success-box">{mensagem}</div>}
      <Card>
        <div className="toolbar">
          <input className="search-input" placeholder="Buscar praga..." value={busca} onChange={(e: ChangeEvent<HTMLInputElement>) => setBusca(e.target.value)} />
          <div className="toolbar-actions">
            <button className="secondary-button compact" onClick={onNavigateOcorrencias}>+ Nova Ocorrência</button>
            <button className="primary-button compact" onClick={nova}>+ Nova Praga</button>
          </div>
        </div>

        <div className="pest-catalog-grid">
          {filtradas.map((p) => {
            const possuiFoto = p.imagem?.startsWith('data:image/')
            return (
              <div className="pest-catalog-card" key={p.codigo}>
                <div className={`pest-catalog-icon ${possuiFoto ? 'has-photo' : 'missing-photo'}`}>
                  {possuiFoto ? (
                    <img src={p.imagem} alt={`Foto de referência: ${p.nome}`} className="pest-catalog-photo" />
                  ) : (
                    <div className="pest-catalog-placeholder"><span>✺</span><small>Sem foto</small></div>
                  )}
                </div>
                <div className="pest-catalog-main">
                  <strong>{p.nome}</strong>
                  <span>{p.descricao}</span>
                  <small>Código #{p.codigo}</small>
                  {p.imagemCredito ? <small>{p.imagemCredito}</small> : <small>Foto de referência ainda não cadastrada.</small>}
                </div>
                <StatusBadge tone={tom(p.nivelRisco) as any}>Risco {p.nivelRisco}</StatusBadge>
                <div className="actions">
                  <button onClick={() => editar(p)}>✎</button>
                  <button className="danger-text" onClick={() => excluir(p.codigo)}>⌫</button>
                </div>
              </div>
            )
          })}
          {!filtradas.length && <EmptyState text="Nenhuma praga cadastrada." />}
        </div>
      </Card>

      {modal && (
        <div className="modal-backdrop" onMouseDown={() => { if (!lendoFoto) setModal(false) }}>
          <form className="modal" onSubmit={salvar} onMouseDown={(e) => e.stopPropagation()}>
            <h2>{editando ? 'Editar Praga' : 'Nova Praga'}</h2>
            <label>Código<input type="number" min="1" required disabled={editando} value={form.codigo || ''} onChange={(e) => setForm({ ...form, codigo: Number(e.target.value) })} /></label>
            <label>Nome<input required value={form.nome} onChange={(e) => setForm({ ...form, nome: e.target.value })} /></label>
            <label>Descrição<textarea required value={form.descricao} onChange={(e) => setForm({ ...form, descricao: e.target.value })} /></label>
            <label>Nível de risco<select value={form.nivelRisco} onChange={(e) => setForm({ ...form, nivelRisco: Number(e.target.value) })}><option value={1}>1 - Baixo</option><option value={2}>2</option><option value={3}>3</option><option value={4}>4 - Alto</option></select></label>
            <label>Foto (opcional)<input type="file" accept="image/jpeg,image/png,image/webp" disabled={lendoFoto} onChange={(e) => { void selecionarFoto(e.target.files?.[0]); e.target.value = '' }} /></label>
            {erroFoto && <ErrorBox message={erroFoto} />}
            {form.imagem?.startsWith('data:image/') && <><img src={form.imagem} alt="Prévia da foto" style={{ maxWidth: '100%', maxHeight: 180, objectFit: 'contain' }} /><button type="button" disabled={lendoFoto} onClick={() => setForm({ ...form, imagem: '', imagemCredito: '' })}>Remover foto</button></>}
            <label>Crédito / fonte da foto<input maxLength={1000} value={form.imagemCredito ?? ''} onChange={(e) => setForm({ ...form, imagemCredito: e.target.value })} /></label>
            <div className="modal-actions"><button type="button" disabled={lendoFoto} onClick={() => setModal(false)}>Cancelar</button><button className="primary-button" type="submit" disabled={lendoFoto}>Salvar</button></div>
          </form>
        </div>
      )}
    </>
  )
}
