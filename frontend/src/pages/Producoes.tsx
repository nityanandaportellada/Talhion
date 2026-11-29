import { useEffect, useMemo, useState, type ChangeEvent, type FormEvent } from 'react'
import { api } from '../api/client'
import type { AppSettings, Producao, Talhao } from '../types'
import { deHectares, formatarArea, paraHectares, simboloUnidade } from '../utils/area'
import { Card, EmptyState, ErrorBox, PageHeader, StatusBadge } from '../components/UI'

const vazio = {
  id: 0,
  codigoTalhao: 0,
  nomeTalhao: '',
  cultura: '',
  area: 0,
  dataPlantio: '',
  dataColheitaPrevista: '',
  dataColheitaReal: '',
  status: 'PLANEJADA' as Producao['status'],
  observacao: '',
  criadoEm: '',
}

export default function Producoes() {
  const [items, setItems] = useState<Producao[]>([])
  const [talhoes, setTalhoes] = useState<Talhao[]>([])
  const [busca, setBusca] = useState('')
  const [culturas,setCulturas]=useState<{id:number;label:string}[]>([])
  useEffect(()=>{api.agroReferencias().then(r=>setCulturas(r.culturas??[])).catch(()=>{})},[])
  const [erro, setErro] = useState('')
  const [modal, setModal] = useState(false)
  const [form, setForm] = useState<Producao>(vazio)
  const [settings, setSettings] = useState<AppSettings | null>(null)
  const [areaDigitada, setAreaDigitada] = useState(0)

  const carregar = async () => {
    try {
      const [producoes, listaTalhoes, config] = await Promise.all([api.listarProducoes(), api.listarTalhoes(), api.obterConfiguracoes()])
      setItems(producoes)
      setTalhoes(listaTalhoes)
      setSettings(config)
    } catch (e) { setErro((e as Error).message) }
  }

  useEffect(() => { void carregar() }, [])

  async function salvar(e: FormEvent) {
    e.preventDefault()
    setErro('')
    try {
      const convertido = { ...form, area: paraHectares(areaDigitada, settings?.unidadeArea ?? 'Hectares (ha)') }
      if (form.id) await api.editarProducao(convertido)
      else await api.criarProducao(convertido)
      setModal(false)
      setForm(vazio)
      await carregar()
    } catch (e) { setErro((e as Error).message) }
  }

  async function excluir(id: number) {
    if (!confirm('Excluir esta produção?')) return
    try { await api.excluirProducao(id); await carregar() } catch (e) { setErro((e as Error).message) }
  }

  const filtrados = useMemo(() => items.filter((i) => `${i.id} ${i.cultura} ${i.nomeTalhao} ${i.status}`.toLowerCase().includes(busca.toLowerCase())), [items, busca])

  const badge = (status: Producao['status']) => {
    const tone = status === 'EM_ANDAMENTO' ? 'green' : status === 'CONCLUIDA' ? 'yellow' : status === 'CANCELADA' ? 'red' : 'gray'
    const label = status.replaceAll('_', ' ')
    return <StatusBadge tone={tone}>{label}</StatusBadge>
  }

  return (
    <>
      <PageHeader title="Produções" subtitle="Gerencie suas produções agrícolas" />
      <ErrorBox message={erro} />
      <Card>
        <div className="toolbar">
          <input className="search-input" placeholder="Buscar produção..." value={busca} onChange={(e: ChangeEvent<HTMLInputElement>) => setBusca(e.target.value)} />
          <button className="primary-button compact" onClick={() => { setForm(vazio); setAreaDigitada(0); setModal(true) }}>+ Nova Produção</button>
        </div>
        <div className="data-table">
          <div className="table-row table-head"><span>ID</span><span>Cultura</span><span>Talhão</span><span>Área ({simboloUnidade(settings?.unidadeArea ?? 'Hectares (ha)')})</span><span>Plantio</span><span>Status</span><span>Ações</span></div>
          {filtrados.map((item) => (
            <div className="table-row" key={item.id}>
              <span>#{String(item.id).padStart(3,'0')}</span>
              <span>{item.cultura}</span>
              <span>{item.nomeTalhao || `T${item.codigoTalhao}`}</span>
              <span>{formatarArea(item.area, settings?.unidadeArea ?? 'Hectares (ha)')}</span>
              <span>{item.dataPlantio || "Não informada"}</span>
              <span>{badge(item.status)}</span>
              <span className="actions"><button onClick={() => { setForm(item); setAreaDigitada(deHectares(item.area, settings?.unidadeArea ?? 'Hectares (ha)')); setModal(true) }}>✎</button><button className="danger-text" onClick={() => excluir(item.id)}>⌫</button></span>
            </div>
          ))}
          {!filtrados.length && <EmptyState text="Nenhuma produção cadastrada." />}
        </div>
      </Card>

      {modal && (
        <div className="modal-backdrop" onMouseDown={() => setModal(false)}>
          <form className="modal" onSubmit={salvar} onMouseDown={(e) => e.stopPropagation()}>
            <h2>{form.id ? 'Editar Produção' : 'Nova Produção'}</h2>
            <label>Talhão<select required value={form.codigoTalhao || ''} onChange={(e) => setForm({ ...form, codigoTalhao: Number(e.target.value) })}><option value="">Selecione...</option>{talhoes.map((t) => <option key={t.codigo} value={t.codigo}>{t.codigo} - {t.nome}</option>)}</select></label>
            <label>Cultura<select required value={form.cultura} onChange={(e) => setForm({ ...form, cultura: e.target.value })}><option value="">Selecione (cadastre em Gestão agrícola)</option>{culturas.map(c=><option key={c.id} value={c.label}>{c.label}</option>)}{form.cultura&&!culturas.some(c=>c.label===form.cultura)&&<option>{form.cultura}</option>}</select></label>
            <label>Área ({simboloUnidade(settings?.unidadeArea ?? 'Hectares (ha)')})<input required type="number" min="0.0001" step="0.0001" value={areaDigitada || ''} onChange={(e) => setAreaDigitada(Number(e.target.value))} /></label>
            <label>Data de plantio<input required={!form.id || !!items.find(p => p.id === form.id)?.dataPlantio} type="date" value={form.dataPlantio} onChange={(e) => setForm({ ...form, dataPlantio: e.target.value })} /></label>
            <label>Colheita prevista<input type="date" value={form.dataColheitaPrevista} onChange={(e) => setForm({ ...form, dataColheitaPrevista: e.target.value })} /></label>
            <label>Colheita realizada<input type="date" value={form.dataColheitaReal} onChange={e=>setForm({...form,dataColheitaReal:e.target.value})}/></label>
            <label>Status<select value={form.status} onChange={(e) => setForm({ ...form, status: e.target.value as Producao['status'] })}><option value="PLANEJADA">Planejada</option><option value="EM_ANDAMENTO">Em andamento</option><option value="CONCLUIDA">Concluída</option><option value="CANCELADA">Cancelada</option></select></label>
            <label>Observação<textarea value={form.observacao} onChange={(e) => setForm({ ...form, observacao: e.target.value })} /></label>
            <div className="modal-actions"><button type="button" onClick={() => setModal(false)}>Cancelar</button><button className="primary-button" type="submit">Salvar</button></div>
          </form>
        </div>
      )}
    </>
  )
}
