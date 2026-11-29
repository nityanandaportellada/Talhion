export const unidadesArea = [
  'Hectares (ha)',
  'Metros quadrados (m²)',
  'Quilômetros quadrados (km²)',
  'Acres (ac)',
  'Alqueire paulista',
  'Alqueire mineiro/goiano',
] as const

const hectaresPorUnidade: Record<string, number> = {
  'Hectares (ha)': 1,
  'Metros quadrados (m²)': 0.0001,
  'Quilômetros quadrados (km²)': 100,
  'Acres (ac)': 0.40468564224,
  'Alqueire paulista': 2.42,
  'Alqueire mineiro/goiano': 4.84,
}

export function paraHectares(valor: number, unidade: string) {
  return valor * (hectaresPorUnidade[unidade] ?? 1)
}

export function deHectares(valor: number, unidade: string) {
  return valor / (hectaresPorUnidade[unidade] ?? 1)
}

export function simboloUnidade(unidade: string) {
  if (unidade === 'Hectares (ha)') return 'ha'
  if (unidade === 'Metros quadrados (m²)') return 'm²'
  if (unidade === 'Quilômetros quadrados (km²)') return 'km²'
  if (unidade === 'Acres (ac)') return 'ac'
  if (unidade === 'Alqueire paulista') return 'alq. paulista'
  if (unidade === 'Alqueire mineiro/goiano') return 'alq. mineiro/goiano'
  return unidade
}

export function formatarArea(hectares: number, unidade: string) {
  return `${deHectares(hectares, unidade).toLocaleString('pt-BR', { maximumFractionDigits: 4 })} ${simboloUnidade(unidade)}`
}
