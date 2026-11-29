"""Importa fotos de referência licenciadas, sem sobrescrever imagens já existentes.
Executar após a primeira inicialização do schema 9, com o sistema fechado.
Python 3, somente biblioteca padrão. A conexão com a internet é indispensável.
"""
import argparse
import base64
import datetime
import json
import pathlib
import sqlite3
import sys
import time
import unicodedata
import urllib.parse
import urllib.request

# Nome do catálogo, táxon de referência (não identifica espécimes da propriedade).
CATALOGO = {
    1: (('formiga',), 'Atta sexdens'),
    2: (('bicheira-da-raiz',), 'Oryzophagus oryzae'),
    3: (('lagarta-da-folha',), 'Mocis latipes'),
    4: (('lagarta-do-cartucho',), 'Spodoptera frugiperda'),
    5: (('percevejo-do-colmo',), 'Tibraca limbativentris'),
    6: (('percevejo-das-pan?culas', 'percevejo-das-paniculas'), 'Oebalus poecilus'),
    7: (('pulg?es', 'pulgoes'), 'Aphis gossypii'),
    8: (('cigarra',), 'Quesada gigas'),
    9: (('acaro',), 'Tetranychus urticae'),
    10: (('lesma e caracois',), 'Deroceras reticulatum'),
    11: (('broca-do-colmo',), 'Diatraea saccharalis'),
}
# Fotografias verificadas nas páginas de descrição do Commons. Se não estiverem
# disponíveis dentro do limite de tamanho, consulta as observações do iNaturalist.
COMMONS = {
    3: ('Mocis_latipes_larva.jpg', 'Frank Peairs', 'CC BY 3.0 US', 'https://creativecommons.org/licenses/by/3.0/us/'),
    6: ('Oebalus_poecilus_cropped.jpg', 'crawfordaj', 'CC0 1.0', 'https://creativecommons.org/publicdomain/zero/1.0/'),
    7: ('Aphis_gossypii01.jpg', 'Ronald Smith, Auburn University, Bugwood.org', 'CC BY 3.0 US', 'https://creativecommons.org/licenses/by/3.0/us/'),
}
# iNaturalist uses license codes without version; avoid inventing version information.
LICENSES = {'cc0': 'CC0 (ver fonte)', 'cc-by': 'CC BY (ver fonte)', 'cc-by-sa': 'CC BY-SA (ver fonte)'}
MAX = 2 * 1024 * 1024

def norm(s):
    return ''.join(c for c in unicodedata.normalize('NFKD', s.casefold().strip()) if not unicodedata.combining(c))

def get(url, limit=MAX):
    if urllib.parse.urlparse(url).scheme != 'https':
        raise ValueError('URL sem HTTPS')
    req = urllib.request.Request(url, headers={'User-Agent':'Talhion/0.7.1 (local pest photo import; educational agricultural software)'})
    with urllib.request.urlopen(req, timeout=25) as r:
        data = r.read(limit + 1)
    if len(data) > limit:
        raise ValueError('Arquivo excede limite permitido')
    return data

def api(path, **params):
    return json.loads(get('https://api.inaturalist.org/v1/'+path+'?'+urllib.parse.urlencode(params), 8*1024*1024))

def data_uri(data):
    if data.startswith(b'\xff\xd8\xff') and data.endswith(b'\xff\xd9'): mime='jpeg'
    elif data.startswith(b'\x89PNG\r\n\x1a\n') and b'IEND' in data[-20:]: mime='png'
    elif data.startswith(b'RIFF') and data[8:12]==b'WEBP' and int.from_bytes(data[4:8],'little')+8==len(data): mime='webp'
    else: raise ValueError('Resposta não é uma foto JPEG, PNG ou WebP válida pela assinatura')
    return 'data:image/'+mime+';base64,'+base64.b64encode(data).decode('ascii')

def foto(codigo, taxon):
    if codigo in COMMONS:
        file, author, lic, lic_url = COMMONS[codigo]
        try:
            url='https://commons.wikimedia.org/wiki/Special:FilePath/'+urllib.parse.quote(file)+'?width=800'
            image=data_uri(get(url))
            return image, f'Foto de referência: {taxon} — {author}; {lic}: {lic_url}; https://commons.wikimedia.org/wiki/File:{file} (versão de exibição).'
        except Exception as e:
            print(f'  Commons indisponível: {e}; tentando iNaturalist.')
    result=api('taxa', q=taxon, rank='species', per_page=30)
    matches=[x for x in result.get('results',[]) if x.get('name','').casefold()==taxon.casefold() and x.get('rank')=='species' and x.get('is_active',True)]
    if len(matches)!=1: raise ValueError('Táxon não encontrado de forma inequívoca')
    obs=api('observations', taxon_id=matches[0]['id'], quality_grade='research', photos='true', photo_license='cc0,cc-by,cc-by-sa', per_page=30, order_by='votes', order='desc')
    for item in obs.get('results',[]):
        if (item.get('taxon') or {}).get('name','').casefold()!=taxon.casefold(): continue
        for ph in item.get('photos',[]):
            license_code=ph.get('license_code'); attribution=ph.get('attribution'); url=ph.get('url','')
            if license_code not in LICENSES or not attribution or not url or not ph.get('id'): continue
            # A API fornece uma miniatura 'square'; solicita a variante medium.
            url=url.replace('/square.','/medium.').replace('/small.','/medium.')
            try: image=data_uri(get(url))
            except Exception: continue
            source='https://www.inaturalist.org/photos/'+str(ph['id'])
            credit=f'Foto de referência: {taxon} — {attribution}; {LICENSES[license_code]}; {source} (versão de exibição).'
            return image, credit
    raise ValueError('Nenhuma foto com licença permitida encontrada')

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--database', default='talhion.db')
    args=parser.parse_args(); path=pathlib.Path(args.database).resolve()
    if not path.is_file(): parser.error('Banco não encontrado: '+str(path))
    con=sqlite3.connect(path.as_uri()+'?mode=rw', uri=True, timeout=5)
    try:
        schema=con.execute('SELECT versao FROM schema_version WHERE id=1').fetchone()
        if not schema or schema[0]<9: parser.error('Inicie a API atualizada uma vez para migrar ao schema 9; depois encerre o sistema.')
        backup=path.with_name(path.stem+'_backup_fotos_'+datetime.datetime.now().strftime('%Y%m%d_%H%M%S_%f')+'.db')
        with sqlite3.connect(backup) as dest: con.backup(dest)
        print('Backup:',backup)
        rows=con.execute("SELECT codigo,nome,COALESCE(imagem,'') FROM pragas ORDER BY codigo").fetchall()
        ok=0; failed=0; skipped=0
        for code,name,old in rows:
            if old: print(f'{code} {name}: foto existente preservada.'); skipped+=1; continue
            mapping=CATALOGO.get(code)
            if not mapping or norm(name) not in mapping[0]: print(f'{code} {name}: identificação não prevista; cadastrar manualmente.'); failed+=1; continue
            try:
                image,credit=foto(code,mapping[1])
                with con:
                    cur=con.execute("UPDATE pragas SET imagem=?, imagem_credito=? WHERE codigo=? AND nome=? AND COALESCE(imagem,'')=''",(image,credit,code,name))
                    if cur.rowcount!=1: raise ValueError('Registro mudou; atualização não efetuada')
                print(f'{code} {name}: foto importada ({mapping[1]}).'); ok+=1
            except Exception as e:
                print(f'{code} {name}: não importada: {e}'); failed+=1
            time.sleep(1)
        print(f'Importadas: {ok}; preservadas: {skipped}; pendentes: {failed}. Revise as fotos de referência na tela Pragas.')
        if con.execute('PRAGMA integrity_check').fetchone()[0]!='ok': raise RuntimeError('Verificação de integridade do banco falhou.')
        return 1 if failed else 0
    finally: con.close()

if __name__=='__main__': sys.exit(main())
