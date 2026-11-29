import { useEffect, useState } from 'react'
import { api } from '../api/client'
import type { Localizacao, PrevisaoMeteorologica, Talhao } from '../types'
import { Card, ErrorBox, PageHeader } from '../components/UI'

function descricao(c:number){if(c===0)return'Ensolarado';if([1,2,3].includes(c))return'Parcialmente nublado';if([45,48].includes(c))return'Nevoeiro';if(c>=51&&c<=67)return'Chuva';if(c>=71&&c<=77)return'Neve';if(c>=80&&c<=82)return'Pancadas de chuva';if(c>=95)return'Trovoadas';return'Condição variável'}
function icone(c:number){if(c===0)return'☀';if(c<=3)return'⛅';if(c>=51&&c<=82)return'🌧';if(c>=95)return'⛈';return'☁'}

export default function Clima({onNavigateConfiguracoes}:{onNavigateConfiguracoes:()=>void}){
 const [p,setP]=useState<PrevisaoMeteorologica|null>(null)
 const [localizacao,setLocalizacao]=useState<Localizacao|null>(null)
 const [talhoes,setTalhoes]=useState<Talhao[]>([])
 const [codigo,setCodigo]=useState('')
 const [erro,setErro]=useState('')
 const [carregando,setCarregando]=useState(true)

 async function carregar(){
  setCarregando(true);setErro('');setP(null);setLocalizacao(null)
  try{
   const [previsao, local] = await Promise.all([
    codigo ? api.obterPrevisaoTalhao(Number(codigo)) : api.obterPrevisao(),
    api.obterLocalizacao(codigo ? Number(codigo) : undefined).catch(()=>null),
   ])
   setP(previsao)
   setLocalizacao(local)
  }catch(e){setErro((e as Error).message)}finally{setCarregando(false)}
 }

 useEffect(()=>{api.listarTalhoes().then(setTalhoes).catch(e=>setErro(e.message))},[])
 useEffect(()=>{void carregar()},[codigo])

 return <>
  <PageHeader title="Clima" subtitle="Previsão meteorológica de 5 dias para a propriedade ou talhão"/>
  <Card><label>Local da previsão <select value={codigo} disabled={carregando} onChange={e=>setCodigo(e.target.value)}><option value="">Propriedade</option>{talhoes.map(t=><option key={t.codigo} value={t.codigo}>{t.nome}</option>)}</select></label></Card>
  <ErrorBox message={erro}/>
  {erro&&!codigo&&<Card><div className="weather-config-needed"><strong>Localização necessária</strong><p>A previsão usa a latitude e longitude definidas em Configurações.</p><button className="primary-button compact" onClick={onNavigateConfiguracoes}>Abrir Configurações</button></div></Card>}
  {carregando&&!p&&<Card><div className="empty-state">Consultando previsão meteorológica...</div></Card>}
  {p&&<div className="climate-grid">
    <Card className="current-weather">
      <div className="weather-main"><div className="weather-icon">{icone(p.atual.codigoClima)}</div><div><strong>{p.atual.temperatura.toFixed(1)} °C</strong><span>{descricao(p.atual.codigoClima)}</span></div></div>
      <div className="weather-metrics"><div>💧 <span>Umidade</span><b>{p.atual.umidade.toFixed(0)}%</b></div><div>≋ <span>Vento</span><b>{p.atual.vento.toFixed(1)} km/h</b></div><div>☂ <span>Precipitação</span><b>{p.atual.precipitacao.toFixed(1)} mm</b></div></div>
      {localizacao&&<div className="weather-location"><strong>{localizacao.cidade}{localizacao.estado?` - ${localizacao.estado}`:''}</strong><span>{localizacao.pais}</span></div>}
      <small>Coordenadas: {p.latitude.toFixed(5)}, {p.longitude.toFixed(5)} • {p.timezone}</small>
    </Card>
    <Card><div className="section-title">Previsão (5 dias)</div><div className="forecast-row">{p.dias.map(d=><div className="forecast-day" key={d.data}><strong>{new Date(`${d.data}T12:00:00`).toLocaleDateString('pt-BR',{weekday:'short'})}</strong><span className="forecast-icon">{icone(d.codigoClima)}</span><b>{d.temperaturaMaxima.toFixed(0)}° / {d.temperaturaMinima.toFixed(0)}°</b><small>Chuva {d.probabilidadePrecipitacao.toFixed(0)}%</small><small>Umid. máx. {d.umidadeMaxima.toFixed(0)}%</small></div>)}</div></Card>
   </div>}
 </>
}
