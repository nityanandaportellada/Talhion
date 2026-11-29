# Talhion v0.7.1

## Sobre o projeto

O **Talhion** é um sistema de gestão agrícola voltado ao cadastro e monitoramento de talhões, produções, pragas, ocorrências e condições climáticas. O sistema reúne informações para acompanhamento de riscos, alertas, históricos e relatórios da propriedade.

A aplicação possui uma interface web em React e TypeScript, uma API REST em C++17 e um banco de dados SQLite. A interface de terminal permanece no código-fonte como componente opcional, dependente da biblioteca Raylib.

## Funcionalidades

- Autenticação, configuração do primeiro administrador e gerenciamento de usuários.
- Dashboard com indicadores, evolução de riscos e alertas recentes.
- Cadastro e gerenciamento de talhões, produções, pragas e ocorrências.
- Consulta de registros climáticos e previsão meteorológica via Open-Meteo.
- Classificação de riscos, alertas e histórico de eventos.
- Relatórios de produção, clima e pragas, com exportação em CSV e TXT.
- Configuração da propriedade, localização e parâmetros do sistema.

## Tecnologias

| Componente | Tecnologia |
| --- | --- |
| Backend | C++17, cpp-httplib 0.18.1, nlohmann/json 3.12.0 |
| Banco de dados | SQLite3 |
| Frontend | React, TypeScript, Vite |
| Compilação | CMake, G++, MinGW Makefiles, MSYS2 UCRT64 |
| Interface de terminal (opcional) | Raylib |
| Meteorologia | Open-Meteo |

A versão do backend é **0.7.1**. O manifesto do frontend (`frontend/package.json`) identifica a versão **0.6.1**.

## Requisitos para execução no Windows

- MSYS2 com ambiente UCRT64 e ferramentas de compilação instaladas.
- CMake 3.20 ou superior, G++, MinGW Make e SQLite3 (biblioteca e cabeçalhos).
- Git, utilizado pelo CMake para obter cpp-httplib e nlohmann/json na configuração inicial.
- Node.js 24 LTS (recomendado), com npm. O Vite registrado no lockfile exige Node.js 20.19+ na série 20 ou 22.12+.
- PowerShell e navegador web.
- Conexão com a internet para obter dependências ainda não instaladas e consultar a previsão meteorológica.

O inicializador reconhece a instalação padrão do MSYS2 em `C:\msys64\ucrt64\bin`. Para instalações em outro local, disponibilize as ferramentas e bibliotecas correspondentes no PATH antes de executá-lo.

### Preparação do MSYS2

Caso as ferramentas ainda não estejam instaladas, abra o terminal **MSYS2 UCRT64** e execute:

```bash
pacman -S --needed git mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-make mingw-w64-ucrt-x86_64-sqlite3
```

Instale também o Node.js com npm e mantenha o Git acessível no PATH do Windows, conforme necessário. A Raylib não é obrigatória para a aplicação web.

## Inicialização automática

1. Mantenha `iniciar.bat` na raiz do projeto, ao lado do `CMakeLists.txt`.
2. Execute `iniciar.bat` com dois cliques ou pelo terminal.
3. O script verifica os requisitos, reutiliza a configuração existente do CMake e compila a API incrementalmente.
4. As dependências do frontend são verificadas e, se ausentes ou se a verificação falhar, instaladas com `npm ci`.
5. A API e o frontend são iniciados em janelas separadas. Após responderem às verificações HTTP, o navegador é aberto automaticamente.

Endereço da aplicação: **http://127.0.0.1:5173**.

A API utiliza **http://127.0.0.1:8080** e disponibiliza a rota de diagnóstico **http://127.0.0.1:8080/api/health**.

### Reutilização da pasta build

Se `build/CMakeCache.txt` existir, o inicializador utiliza a configuração existente, sem excluir ou recriar a pasta. O comando de compilação incremental atualiza somente o que o sistema de build considerar necessário. O próprio CMake pode regenerar seus arquivos quando a configuração do projeto mudar.

Se a pasta `build` existir sem o cache, ela será configurada no mesmo local. Se não existir, o CMake a criará. Se um cache antigo estiver associado a outro caminho ou compilador, o script apresentará a falha de compilação, sem apagar a pasta automaticamente.

### Encerramento

Encerre os processos nas janelas da API e do frontend com `Ctrl+C` ou feche essas janelas. Fechar somente o navegador não encerra os servidores. Se as portas 8080 ou 5173 estiverem ocupadas, o inicializador interrompe a execução em vez de iniciar uma segunda instância.

## Execução manual

Na raiz do projeto, utilizando um terminal do Windows com as ferramentas UCRT64 no PATH, configure o CMake somente se a configuração ainda não existir:

```bat
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_CXX_COMPILER=g++
```

Compile e execute a API:

```bat
cmake --build build --target talhion_api
build\talhion_api.exe
```

Em outro terminal, na raiz do projeto, execute:

```bat
cd frontend
npm ci
npm run dev -- --strictPort
```

O comando `npm ci` é necessário quando as dependências não estiverem disponíveis ou precisarem ser reinstaladas. Abra `http://127.0.0.1:5173` no navegador.

## Arquitetura

```text
Navegador
    |
Frontend React / TypeScript (Vite, porta 5173)
    |
API REST C++ (cpp-httplib, porta 8080)
    |
Camada de serviços e regras de negócio
    |
SQLite (talhion.db)
```

A API é compilada a partir de `api_main.cpp` e `api_server.cpp`, utilizando a biblioteca interna `talhion_backend`. Os módulos de serviços concentram as operações dos respectivos domínios. A interface de terminal é compilada separadamente pelo CMake quando a Raylib está disponível.

## Estrutura principal

```text
Talhion/
|-- iniciar.bat
|-- README.md
|-- .gitignore
|-- CMakeLists.txt
|-- api_main.cpp
|-- api_server.cpp / api_server.h
|-- api_config.h
|-- database_migrations.cpp / database_migrations.h
|-- modelos.h / resultado.h
|-- *_service.cpp / *_service.h
|-- main.cpp e módulos da interface de terminal
|-- talhion.db
|-- arquivos CSV e TXT
|-- build/                     (gerada pelo CMake)
`-- frontend/
    |-- package.json
    |-- package-lock.json
    |-- .env.example
    |-- vite.config.ts
    `-- src/
        |-- api/
        |-- components/
        |-- pages/
        |-- styles/
        `-- utils/
```

## Banco de dados e primeiro acesso

A API utiliza `talhion.db`, localizado na raiz do projeto, e executa as migrações necessárias ao iniciar. Entre as tabelas estão `talhoes`, `pragas`, `ocorrencias_pragas`, `clima`, `usuarios`, `sessoes`, `producoes`, `configuracoes`, `alertas_persistidos`, `eventos_historico` e `schema_version`.

Quando não houver administrador configurado, a interface permite cadastrar o primeiro usuário, com senha de pelo menos oito caracteres. Se já houver usuários, utilize as credenciais existentes. A inicialização não exclui nem substitui o banco de dados existente.

## Configuração da API

O endereço padrão da API é definido em `api_config.h`. O frontend utiliza `VITE_API_URL`, quando configurada, ou o endereço padrão `http://127.0.0.1:8080`. O arquivo `frontend/.env.example` demonstra essa configuração.

## Controle de versão

A pasta `build/` contém os resultados e arquivos intermediários da compilação. A regra `/build/` no `.gitignore` impede a inclusão de novos arquivos dessa pasta no Git.

Se arquivos da pasta já estiverem rastreados pelo Git, execute uma única vez na raiz do repositório:

```bash
git rm -r --cached --ignore-unmatch -- build/
```

O comando remove os arquivos somente do índice do Git, preservando a pasta local. Registre a alteração no próximo commit. As regras existentes foram mantidas e foram acrescentadas exclusões de dependências instaladas, artefatos do frontend, backups locais e arquivos auxiliares SQLite.

## Atualização cumulativa — schema 10

Esta atualização preserva os arquivos de geolocalização, produções e fotografias das versões anteriores. O banco local **não é substituído**. O schema 10 é aplicado automaticamente pela API. Encerre a API e o frontend, faça backup e extraia o ZIP de atualização na raiz do projeto. Execute `iniciar.bat`; não exclua `build`.

```powershell
& 'C:\msys64\ucrt64\bin\sqlite3.exe' '.\talhion.db' '.backup talhion_antes_schema10.db'
if ($LASTEXITCODE -ne 0) { throw 'Falha no backup; interrompa a atualização.' }
Expand-Archive -LiteralPath "$env:USERPROFILE\Downloads\Talhion_evolucao_schema10.zip" -DestinationPath . -Force
.\iniciar.bat
```

Ao iniciar, a API cria/verifica uma cópia diária em `backups/` antes de migrar. Não apague o backup anterior até verificar o funcionamento. O backup externo acima deve ser realizado mesmo se já houver um backup diário. Para restaurar, encerre todos os processos, preserve uma cópia do banco atual e dos arquivos WAL/SHM correspondentes, e restaure uma cópia íntegra em um diretório separado antes de substituir o banco de trabalho.

### Novas áreas

No menu **Gestão agrícola**, os cadastros e consultas são organizados por módulo: culturas, cultivares, safras, detalhes das produções, fichas fitossanitárias, vínculos cultura–praga, monitoramento, tratamentos, evidências fotográficas geolocalizadas, caderno de campo, irrigação, análises de solo, insumos, movimentos de estoque, colheitas, financeiro, máquinas, manutenções, limites geográficos, perfis de risco, sensores, NDVI, históricos, alertas, indicadores e auditoria (administrador). Os formulários utilizam as referências existentes e restrições do SQLite. Os cadastros de produção selecionam culturas do catálogo; grafias preexistentes `cafe` e `Cafe` passam a `Café`. Datas de plantio/colheita ausentes continuam sem preenchimento; datas legadas DD/MM/AAAA de produções e ocorrências são migradas para ISO. As somas de áreas de produções **em andamento** não podem ultrapassar a área do talhão. O saldo agregado de insumo não pode ficar negativo. Não há controle temporal de saldo por lote.

### Clima, risco e notificações

O processo local da API consulta o clima a cada 15 minutos enquanto estiver aberto. As estimativas atuais do Open-Meteo (`clima_amostras`) são separadas das previsões futuras (`clima_previsoes`); não são medições de estação meteorológica. `emitido_em` guarda a referência temporal `current.time` recebida do modelo, não o horário oficial de emissão de uma rodada meteorológica. Não há preenchimento retroativo fictício. O Dashboard apresenta o maior índice disponível, cobertura, áreas, lista de talhões prioritários e colheitas previstas. Risco genérico sem ocorrência ou sem previsão fica indisponível. O índice genérico mantém o modelo anterior para compatibilidade. Alertas de clima são agrupados por coordenada exata e data; avisos de risco genérico são emitidos a partir de 60%, para reduzir ruído. Alertas legados climáticos/de risco são arquivados (expirados), não apagados; novos alertas têm estados novo, visualizado, em tratamento, resolvido e expirado. Alertas de pragas existentes permanecem. O painel de acompanhamento fica em Gestão agrícola.

O índice agronômico experimental separado usa os pesos propostos (25% infestação, 25% clima, 20% suscetibilidade, 15% histórico, 10% fase e 5% risco residual). Para calcular: vincule a cultura à praga, informe a fase da produção e cadastre um perfil com fonte técnica; registre monitoramentos e indique se houve controle. Se houve controle, registre eficácia observada em uma reavaliação associada à produção e à praga. Se não houve controle, o componente residual usa 100 como ausência de redução por controle. O clima considera três condições configuradas (temperatura média, umidade máxima e chuva). Sem parâmetros ou dados, o sistema não calcula o índice experimental. Os pesos e critérios NÃO são validados agronomicamente e não constituem probabilidade de infestação ou prescrição de tratamento. O módulo não substitui o modelo genérico do Dashboard.

### Geografia e agricultura de precisão

O mapa esquemático local apresenta pontos, polígonos, zoom e cores de risco; o link externo abre a localização no OpenStreetMap. Aceita GeoJSON Polygon ou Feature com Polygon e KML de um único polígono sem buracos. Calcula área esférica aproximada, sem alterar a área cadastrada do talhão. Não há mapa-base integrado ou delimitação desenhada diretamente no mapa. NDVI é calculado a partir de reflectâncias vermelho/NIR importadas e documentadas; não busca automaticamente cenas Sentinel-2. Sensores podem enviar registros pela rota autenticada `POST /api/agro/sensores` com `talhao_id`, `instante`, `sensor`, `variavel`, `valor`, `unidade`, `origem`; não inclui provisionamento de dispositivos ou protocolo MQTT. A identificação de pragas por IA, obtenção automática de imagens de satélite e integração física com sensores continuam pendentes.

### Segurança e Git

A sessão expira após 24 horas; alterações de senha, perfil ou estado ativo revogam as sessões do usuário. Perfis ADMIN, PRODUTOR, AGRONOMO e OPERADOR estão disponíveis. O operador pode registrar ocorrências e atividades de campo, monitoramento, tratamento, irrigação, evidências e sensores; o gerenciamento de usuários e as configurações permanecem restritos ao administrador. As permissões de leitura ainda não separam propriedades nem restringem integralmente dados financeiros. A auditoria registra operações de escrita HTTP bem-sucedidas com usuário, método, rota e horário, sem registrar corpo ou senha; não é uma trilha de diferenças campo a campo nem inclui alterações feitas diretamente pelo SQLite.

Por decisão do projeto, **`talhion.db` continua rastreável no Git**. `.gitignore` exclui `build`, `node_modules`, `dist`, backups locais e arquivos auxiliares WAL/SHM. Antes de versionar o banco, encerre a API e execute `PRAGMA wal_checkpoint(TRUNCATE);` com o SQLite. O arquivo de banco pode conter hashes de senha, sessões e dados da propriedade: mantenha o acesso ao repositório restrito e não exponha dados reais publicamente. Não foi feita limpeza do histórico Git nem alteração de credenciais.

### Validação e limitações desta entrega

- Testes de migração em cópias dos schemas 7 e 9, reexecução sem duplicação, integridade, áreas, estoque, datas, sessão e consulta de relatórios.
- Teste do risco, Dashboard e agrupamento de alertas com meteorologia simulada (sem acesso externo).
- Verificação de tipos TypeScript com compilador global e sintaxe dos serviços C++ que não dependem de bibliotecas externas.
- Não foram executados o build completo do frontend, a compilação integrada da API (cpp-httplib/nlohmann indisponíveis no ambiente), o teste real no Windows, nem chamadas reais ao Open-Meteo/Nominatim. O download das fotografias antigas continua dependente do script `importar_fotos_pragas.py` já entregue.
- O novo CRUD e a integração dos mapas, fotos, índices detalhados e dispositivos devem passar por homologação integrada. Os limites da listagem genérica são 10.000 registros, sem paginação nesta entrega.

Os testes C++ em `tests/` devem ser executados somente em cópias descartáveis do banco. O teste `test_schema10.cpp` escreve dados artificiais e altera uma credencial **na cópia de teste**; nunca use o banco de produção como argumento. `test_risco_notificacoes.cpp` utiliza banco em memória e previsões simuladas.
