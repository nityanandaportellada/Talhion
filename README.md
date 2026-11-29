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

O comando remove os arquivos somente do índice do Git, preservando a pasta local. Registre a alteração no próximo commit. As demais regras existentes do `.gitignore` foram mantidas.
