import { useEffect, useMemo, useState, type ChangeEvent, type FormEvent } from 'react'
import { api } from '../api/client'
import type { AppSettings, Talhao } from '../types'
import { deHectares, formatarArea, paraHectares, simboloUnidade } from '../utils/area'
import { Card, EmptyState, ErrorBox, PageHeader } from '../components/UI'

const vazio: Talhao = {
  codigo: 0,
  nome: '',
  area: 0,
  plantacao: '',
  localizacao: '',
  latitude: null,
  longitude: null,
}

export default function Talhoes() {
  const [items, setItems] = useState<Talhao[]>([])
  const [busca, setBusca] = useState('')
  const [erro, setErro] = useState('')
  const [mensagem, setMensagem] = useState('')
  const [modal, setModal] = useState(false)
  const [form, setForm] = useState<Talhao>(vazio)
  const [editando, setEditando] = useState(false)
  const [settings, setSettings] = useState<AppSettings | null>(null)
  const [areaDigitada, setAreaDigitada] = useState(0)

  const carregar = async () => {
    setErro('')
    try {
      const [lista, config] = await Promise.all([api.listarTalhoes(), api.obterConfiguracoes()])
      setItems(lista)
      setSettings(config)
    } catch (e) {
      setErro((e as Error).message)
    }
  }

  useEffect(() => { void carregar() }, [])

  const filtrados = useMemo(
    () => items.filter((item) =>
      `${item.codigo} ${item.nome} ${item.plantacao} ${item.localizacao} ${item.latitude ?? ""} ${item.longitude ?? ""}`
        .toLowerCase()
        .includes(busca.toLowerCase())
    ),
    [items, busca],
  )

  function abrirNovo() {
    setForm(vazio)
    setAreaDigitada(0)
    setEditando(false)
    setMensagem('')
    setModal(true)
  }

  function abrirEdicao(item: Talhao) {
    setForm(item)
    setAreaDigitada(deHectares(item.area, settings?.unidadeArea ?? 'Hectares (ha)'))
    setEditando(true)
    setMensagem('')
    setModal(true)
  }

  async function salvar(event: FormEvent) {
    event.preventDefault()
    setErro('')
    setMensagem('')

    try {
      if (editando) {
        await api.editarTalhao({ ...form, area: paraHectares(areaDigitada, settings?.unidadeArea ?? 'Hectares (ha)') })
        setMensagem('Talhão atualizado com sucesso.')
      } else {
        await api.criarTalhao({ ...form, area: paraHectares(areaDigitada, settings?.unidadeArea ?? 'Hectares (ha)') })
        setMensagem('Talhão cadastrado com sucesso.')
      }

      setModal(false)
      setForm(vazio)
      await carregar()
    } catch (e) {
      setErro((e as Error).message)
    }
  }

  async function excluir(codigo: number) {
    if (!confirm('Excluir este talhão? O sistema impedirá a exclusão se houver registros dependentes.')) return

    setErro('')
    setMensagem('')

    try {
      await api.excluirTalhao(codigo)
      setMensagem('Talhão excluído com sucesso.')
      await carregar()
    } catch (e) {
      setErro((e as Error).message)
    }
  }

  return (
    <>
      <PageHeader title="Talhões" subtitle="Cadastre e gerencie as áreas físicas da propriedade" />
      <ErrorBox message={erro} />
      {mensagem && <div className="success-box">{mensagem}</div>}

      <Card>
        <div className="toolbar">
          <input
            className="search-input"
            placeholder="Buscar talhão..."
            value={busca}
            onChange={(e: ChangeEvent<HTMLInputElement>) => setBusca(e.target.value)}
          />
          <button className="primary-button compact" onClick={abrirNovo}>+ Novo Talhão</button>
        </div>

        <div className="data-table talhoes-table">
          <div className="table-row table-head talhao-row">
            <span>Código</span>
            <span>Nome</span>
            <span>Área ({simboloUnidade(settings?.unidadeArea ?? 'Hectares (ha)')})</span>
            <span>Plantação atual</span>
            <span>Localização</span>
            <span>Ações</span>
          </div>

          {filtrados.map((item) => (
            <div className="table-row talhao-row" key={item.codigo}>
              <span>T{String(item.codigo).padStart(2, '0')}</span>
              <span>{item.nome}</span>
              <span>{formatarArea(item.area, settings?.unidadeArea ?? 'Hectares (ha)')}</span>
              <span>{item.plantacao || "Sem produção ativa"}</span>
              <span>{item.latitude !== null && item.longitude !== null ? (item.localizacao || "Localidade indisponível") : "Coordenadas pendentes"}</span>
              <span className="actions">
                <button title="Editar talhão" onClick={() => abrirEdicao(item)}>✎</button>
                <button title="Excluir talhão" className="danger-text" onClick={() => excluir(item.codigo)}>⌫</button>
              </span>
            </div>
          ))}

          {!filtrados.length && <EmptyState text="Nenhum talhão cadastrado." />}
        </div>
      </Card>

      {modal && (
        <div className="modal-backdrop" onMouseDown={() => setModal(false)}>
          <form className="modal" onSubmit={salvar} onMouseDown={(e: any) => e.stopPropagation()}>
            <div className="modal-title">{editando ? 'Editar Talhão' : 'Novo Talhão'}</div>

            <label>
              Código
              <input
                type="number"
                min="1"
                required
                disabled={editando}
                value={form.codigo || ''}
                onChange={(e: ChangeEvent<HTMLInputElement>) => setForm({ ...form, codigo: Number(e.target.value) })}
              />
            </label>

            <label>
              Nome
              <input
                required
                value={form.nome}
                onChange={(e: ChangeEvent<HTMLInputElement>) => setForm({ ...form, nome: e.target.value })}
              />
            </label>

            <label>
              Área ({simboloUnidade(settings?.unidadeArea ?? 'Hectares (ha)')})
              <input
                type="number"
                min="0.01"
                step="0.01"
                required
                value={areaDigitada || ''}
                onChange={(e: ChangeEvent<HTMLInputElement>) => setAreaDigitada(Number(e.target.value))}
              />
            </label>

            <label>
              Plantação atual (gerenciada em Produções)
              <input readOnly value={form.plantacao || 'Sem produção ativa'} />
            </label>

            <label>
              Latitude
              <input type="number" min="-90" max="90" step="any" required
                value={form.latitude ?? ''}
                onChange={(e: ChangeEvent<HTMLInputElement>) => setForm({ ...form, latitude: e.target.value === '' ? null : Number(e.target.value) })} />
            </label>
            <label>
              Longitude
              <input type="number" min="-180" max="180" step="any" required
                value={form.longitude ?? ''}
                onChange={(e: ChangeEvent<HTMLInputElement>) => setForm({ ...form, longitude: e.target.value === '' ? null : Number(e.target.value) })} />
            </label>

            <div className="modal-actions">
              <button type="button" onClick={() => setModal(false)}>Cancelar</button>
              <button className="primary-button compact" type="submit">Salvar</button>
            </div>
          </form>
        </div>
      )}
    </>
  )
}
