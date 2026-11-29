import { useEffect, useMemo, useState, type FormEvent } from 'react'
import { api } from '../api/client'
import type { Ocorrencia, Praga, Producao, Talhao } from '../types'
import { Card, EmptyState, ErrorBox, PageHeader, StatusBadge } from '../components/UI'

const vazio: Ocorrencia = { codigo:0,codigoPraga:0,codigoTalhao:0,idProducao:0,nivelInfestacao:1,areaAfetada:0,incidenciaPercentual:0,data:'' }

export default function Ocorrencias(){
  const [items,setItems]=useState<Ocorrencia[]>([]), [pragas,setPragas]=useState<Praga[]>([]), [talhoes,setTalhoes]=useState<Talhao[]>([]), [producoes,setProducoes]=useState<Producao[]>([])
  const [erro,setErro]=useState(''), [mensagem,setMensagem]=useState(''), [modal,setModal]=useState(false), [editando,setEditando]=useState(false), [form,setForm]=useState<Ocorrencia>(vazio)

  async function carregar(){
    try{ const [o,p,t,prod]=await Promise.all([api.listarOcorrencias(),api.listarPragas(),api.listarTalhoes(),api.listarProducoes()]); setItems(o);setPragas(p);setTalhoes(t);setProducoes(prod) }catch(e){setErro((e as Error).message)}
  }
  useEffect(()=>{void carregar()},[])

  const producoesTalhao=useMemo(()=>producoes.filter(p=>p.codigoTalhao===form.codigoTalhao),[producoes,form.codigoTalhao])
  const nomePraga=(id:number)=>pragas.find(p=>p.codigo===id)?.nome??`Praga #${id}`
  const nomeTalhao=(id:number)=>talhoes.find(t=>t.codigo===id)?.nome??`T${id}`

  function nova(){setForm(vazio);setEditando(false);setModal(true);setMensagem('')}
  function editar(o:Ocorrencia){setForm(o);setEditando(true);setModal(true);setMensagem('')}

  async function salvar(e:FormEvent){e.preventDefault();setErro('');try{if(editando)await api.editarOcorrencia(form);else await api.criarOcorrencia(form);setMensagem(editando?'Ocorrência atualizada.':'Ocorrência registrada.');setModal(false);await carregar()}catch(e){setErro((e as Error).message)}}
  async function excluir(id:number){if(!confirm('Excluir esta ocorrência?'))return;try{await api.excluirOcorrencia(id);setMensagem('Ocorrência excluída.');await carregar()}catch(e){setErro((e as Error).message)}}

  return <>
    <PageHeader title="Ocorrências" subtitle="Vincule pragas cadastradas aos talhões onde foram observadas"/>
    <ErrorBox message={erro}/>{mensagem&&<div className="success-box">{mensagem}</div>}
    <Card>
      <div className="toolbar"><div className="mapping-note compact-note">Cada ocorrência exige uma Praga e um Talhão. O vínculo com uma Produção do mesmo talhão é opcional.</div><button className="primary-button compact" onClick={nova}>+ Nova Ocorrência</button></div>
      <div className="occurrence-table">
        <div className="occurrence-row occurrence-head"><span>Código</span><span>Praga</span><span>Talhão</span><span>Produção</span><span>Infestação</span><span>Área afetada</span><span>Data</span><span>Ações</span></div>
        {items.map(o=><div className="occurrence-row" key={o.codigo}><span>#{o.codigo}</span><span>{nomePraga(o.codigoPraga)}</span><span>{nomeTalhao(o.codigoTalhao)}</span><span>{o.idProducao?`#${o.idProducao}`:'—'}</span><span><StatusBadge tone={o.nivelInfestacao>=4?'red':o.nivelInfestacao>=3?'yellow':'green'}>Nível {o.nivelInfestacao}</StatusBadge></span><span>{o.areaAfetada.toFixed(2)} ha</span><span>{o.data}</span><span className="actions"><button onClick={()=>editar(o)}>✎</button><button className="danger-text" onClick={()=>excluir(o.codigo)}>⌫</button></span></div>)}
        {!items.length&&<EmptyState text="Nenhuma ocorrência registrada."/>}
      </div>
    </Card>

    {modal&&<div className="modal-backdrop" onMouseDown={()=>setModal(false)}><form className="modal" onSubmit={salvar} onMouseDown={(e)=>e.stopPropagation()}>
      <h2>{editando?'Editar Ocorrência':'Nova Ocorrência'}</h2>
      <label>Código<input type="number" min="1" required disabled={editando} value={form.codigo||''} onChange={e=>setForm({...form,codigo:Number(e.target.value)})}/></label>
      <label>Praga<select required value={form.codigoPraga||''} onChange={e=>setForm({...form,codigoPraga:Number(e.target.value)})}><option value="">Selecione...</option>{pragas.map(p=><option key={p.codigo} value={p.codigo}>{p.codigo} - {p.nome}</option>)}</select></label>
      <label>Talhão<select required value={form.codigoTalhao||''} onChange={e=>setForm({...form,codigoTalhao:Number(e.target.value),idProducao:0})}><option value="">Selecione...</option>{talhoes.map(t=><option key={t.codigo} value={t.codigo}>{t.codigo} - {t.nome}</option>)}</select></label>
      <label>Produção do talhão (opcional)<select value={form.idProducao||0} onChange={e=>setForm({...form,idProducao:Number(e.target.value)})}><option value={0}>Sem vínculo com produção</option>{producoesTalhao.map(p=><option key={p.id} value={p.id}>#{p.id} - {p.cultura} ({p.status.replaceAll('_',' ')})</option>)}</select></label>
      <label>Nível de infestação<select value={form.nivelInfestacao} onChange={e=>setForm({...form,nivelInfestacao:Number(e.target.value)})}><option value={1}>1 - Baixo</option><option value={2}>2</option><option value={3}>3</option><option value={4}>4 - Alto</option></select></label>
      <label>Área afetada (ha)<input type="number" min="0.01" step="0.01" required value={form.areaAfetada||''} onChange={e=>setForm({...form,areaAfetada:Number(e.target.value)})}/></label>
      <label>Data<input type="date" required value={form.data} onChange={e=>setForm({...form,data:e.target.value})}/></label>
      <div className="modal-actions"><button type="button" onClick={()=>setModal(false)}>Cancelar</button><button className="primary-button" type="submit">Salvar</button></div>
    </form></div>}
  </>
}
