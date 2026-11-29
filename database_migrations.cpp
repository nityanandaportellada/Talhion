//Modulo responsavel por aplicar alteracoes incrementais no banco sem apagar os dados existentes

#include "database_migrations.h"

#include <iostream>
#include <string>

namespace {

bool executarSql(sqlite3 *db, const std::string &sql)
{
    char *erro = nullptr;

    if (sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &erro) != SQLITE_OK) {
        std::cerr << "Erro de migracao: " << (erro ? erro : "erro desconhecido") << "\n";
        sqlite3_free(erro);
        return false;
    }

    return true;
}

bool colunaExiste(sqlite3 *db, const std::string &tabela, const std::string &coluna)
{
    sqlite3_stmt *stmt = nullptr;
    std::string sql = "PRAGMA table_info(" + tabela + ");";

    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }

    bool existe = false;

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const unsigned char *nome = sqlite3_column_text(stmt, 1);

        if (nome && coluna == reinterpret_cast<const char *>(nome)) {
            existe = true;
            break;
        }
    }

    sqlite3_finalize(stmt);
    return existe;
}

bool adicionarColunaSeNecessario(
    sqlite3 *db,
    const std::string &tabela,
    const std::string &coluna,
    const std::string &definicao
)
{
    if (colunaExiste(db, tabela, coluna)) {
        return true;
    }

    return executarSql(
        db,
        "ALTER TABLE " + tabela + " ADD COLUMN " + coluna + " " + definicao + ";"
    );
}

bool registrarVersao(sqlite3 *db, int versao)
{
    return executarSql(
        db,
        "INSERT INTO schema_version(id, versao) VALUES(1, " + std::to_string(versao) + ") "
        "ON CONFLICT(id) DO UPDATE SET versao = excluded.versao;"
    );
}

bool migracaoBase(sqlite3 *db)
{
    const char *sql =
        "PRAGMA foreign_keys = ON;"
        "CREATE TABLE IF NOT EXISTS talhoes ("
        "codigo INTEGER PRIMARY KEY,"
        "nome TEXT NOT NULL,"
        "area REAL NOT NULL,"
        "plantacao TEXT NOT NULL,"
        "localizacao TEXT NOT NULL"
        ");"
        "CREATE TABLE IF NOT EXISTS pragas ("
        "codigo INTEGER PRIMARY KEY,"
        "nome TEXT NOT NULL,"
        "descricao TEXT NOT NULL,"
        "nivel_risco INTEGER NOT NULL"
        ");"
        "CREATE TABLE IF NOT EXISTS ocorrencias_pragas ("
        "codigo INTEGER PRIMARY KEY,"
        "codigo_praga INTEGER NOT NULL,"
        "codigo_talhao INTEGER NOT NULL,"
        "nivel_infestacao INTEGER NOT NULL,"
        "area_afetada REAL NOT NULL,"
        "data TEXT NOT NULL,"
        "FOREIGN KEY(codigo_praga) REFERENCES pragas(codigo),"
        "FOREIGN KEY(codigo_talhao) REFERENCES talhoes(codigo)"
        ");"
        "CREATE TABLE IF NOT EXISTS clima ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "codigo_talhao INTEGER NOT NULL,"
        "temperatura REAL NOT NULL,"
        "umidade REAL NOT NULL,"
        "data TEXT NOT NULL,"
        "hora TEXT NOT NULL,"
        "FOREIGN KEY(codigo_talhao) REFERENCES talhoes(codigo)"
        ");";

    return executarSql(db, sql);
}

bool migracaoV6(sqlite3 *db)
{
    const char *sql =
        "CREATE TABLE IF NOT EXISTS usuarios ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "nome TEXT NOT NULL,"
        "usuario TEXT NOT NULL UNIQUE,"
        "senha_hash TEXT NOT NULL,"
        "senha_salt TEXT NOT NULL,"
        "perfil TEXT NOT NULL DEFAULT 'ADMIN',"
        "ativo INTEGER NOT NULL DEFAULT 1,"
        "deve_trocar_senha INTEGER NOT NULL DEFAULT 0,"
        "criado_em TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,"
        "atualizado_em TEXT"
        ");"
        "CREATE TABLE IF NOT EXISTS sessoes ("
        "token TEXT PRIMARY KEY,"
        "usuario_id INTEGER NOT NULL,"
        "criado_em TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,"
        "FOREIGN KEY(usuario_id) REFERENCES usuarios(id) ON DELETE CASCADE"
        ");"
        "CREATE TABLE IF NOT EXISTS producoes ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "codigo_talhao INTEGER NOT NULL,"
        "cultura TEXT NOT NULL,"
        "area REAL NOT NULL,"
        "data_plantio TEXT NOT NULL,"
        "data_colheita_prevista TEXT,"
        "data_colheita_real TEXT,"
        "status TEXT NOT NULL DEFAULT 'PLANEJADA',"
        "observacao TEXT,"
        "criado_em TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,"
        "FOREIGN KEY(codigo_talhao) REFERENCES talhoes(codigo)"
        ");"
        "CREATE TABLE IF NOT EXISTS configuracoes ("
        "id INTEGER PRIMARY KEY CHECK(id = 1),"
        "nome_propriedade TEXT NOT NULL DEFAULT 'Fazenda Talhion',"
        "unidade_area TEXT NOT NULL DEFAULT 'Hectares (ha)',"
        "idioma TEXT NOT NULL DEFAULT 'Português (Brasil)',"
        "alerta_pragas INTEGER NOT NULL DEFAULT 1,"
        "alerta_clima INTEGER NOT NULL DEFAULT 1,"
        "alerta_risco INTEGER NOT NULL DEFAULT 1,"
        "relatorios_automaticos INTEGER NOT NULL DEFAULT 0,"
        "latitude REAL NOT NULL DEFAULT 0,"
        "longitude REAL NOT NULL DEFAULT 0,"
        "peso_pragas REAL NOT NULL DEFAULT 0.50,"
        "peso_clima REAL NOT NULL DEFAULT 0.30,"
        "peso_historico REAL NOT NULL DEFAULT 0.20"
        ");"
        "INSERT OR IGNORE INTO configuracoes(id) VALUES(1);"
        "CREATE TABLE IF NOT EXISTS alertas_persistidos ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "tipo TEXT NOT NULL,"
        "severidade TEXT NOT NULL,"
        "titulo TEXT NOT NULL,"
        "mensagem TEXT NOT NULL,"
        "codigo_talhao INTEGER,"
        "id_producao INTEGER,"
        "lido INTEGER NOT NULL DEFAULT 0,"
        "chave_origem TEXT NOT NULL UNIQUE,"
        "criado_em TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,"
        "FOREIGN KEY(codigo_talhao) REFERENCES talhoes(codigo),"
        "FOREIGN KEY(id_producao) REFERENCES producoes(id)"
        ");"
        "CREATE TABLE IF NOT EXISTS eventos_historico ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "tipo TEXT NOT NULL,"
        "descricao TEXT NOT NULL,"
        "codigo_talhao INTEGER,"
        "id_producao INTEGER,"
        "data_hora TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP"
        ");"
        "CREATE INDEX IF NOT EXISTS idx_producoes_talhao ON producoes(codigo_talhao);"
        "CREATE INDEX IF NOT EXISTS idx_alertas_lido ON alertas_persistidos(lido);"
        "CREATE INDEX IF NOT EXISTS idx_alertas_tipo ON alertas_persistidos(tipo);";

    if (!executarSql(db, sql)) {
        return false;
    }

    if (!adicionarColunaSeNecessario(db, "pragas", "imagem", "TEXT")) {
        return false;
    }

    if (!adicionarColunaSeNecessario(db, "ocorrencias_pragas", "id_producao", "INTEGER REFERENCES producoes(id)")) {
        return false;
    }

    return true;
}


bool migracaoV7(sqlite3 *db)
{
    if (!adicionarColunaSeNecessario(
            db,
            "configuracoes",
            "localizacao_configurada",
            "INTEGER NOT NULL DEFAULT 0"
        )) {
        return false;
    }

    const char *sql =
        "UPDATE configuracoes SET localizacao_configurada=1 "
        "WHERE id=1 AND (latitude<>0 OR longitude<>0);"
        //Os registros climaticos manuais deixam de fazer parte da regra de negocio na v0.7
        ""
        //Alertas de clima e risco anteriores foram calculados com clima manual e precisam ser regenerados
        "";

    return executarSql(db, sql);
}

}

int obterVersaoSchema(sqlite3 *db)
{
    if (!executarSql(
            db,
            "CREATE TABLE IF NOT EXISTS schema_version (id INTEGER PRIMARY KEY CHECK(id = 1), versao INTEGER NOT NULL);"
        )) {
        return 0;
    }

    sqlite3_stmt *stmt = nullptr;
    int versao = 0;

    if (sqlite3_prepare_v2(db, "SELECT versao FROM schema_version WHERE id = 1;", -1, &stmt, nullptr) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            versao = sqlite3_column_int(stmt, 0);
        }
    }

    sqlite3_finalize(stmt);
    return versao;
}

bool aplicarMigracoes(sqlite3 *db)
{
    if (!db) {
        return false;
    }

    if (!executarSql(db, "PRAGMA foreign_keys = ON;")) {
        return false;
    }

    sqlite3_busy_timeout(db, 5000);
    executarSql(db, "PRAGMA journal_mode = WAL;");

    if (!executarSql(
            db,
            "CREATE TABLE IF NOT EXISTS schema_version (id INTEGER PRIMARY KEY CHECK(id = 1), versao INTEGER NOT NULL);"
        )) {
        return false;
    }

    if (!migracaoBase(db)) {
        return false;
    }

    if (!migracaoV6(db)) {
        return false;
    }

    if (obterVersaoSchema(db) < 7 && !migracaoV7(db)) {
        return false;
    }

    if (!adicionarColunaSeNecessario(db, "talhoes", "latitude", "REAL CHECK(latitude BETWEEN -90 AND 90)") ||
        !adicionarColunaSeNecessario(db, "talhoes", "longitude", "REAL CHECK(longitude BETWEEN -180 AND 180)")) return false;
    if (obterVersaoSchema(db) < 9) {
        if (!executarSql(db, "BEGIN IMMEDIATE;")) return false;
        const char *sql = R"SQL(
INSERT INTO producoes(codigo_talhao,cultura,area,data_plantio,status,observacao)
SELECT t.codigo, trim(t.plantacao), t.area, '', 'EM_ANDAMENTO', 'Migrado do cadastro de talhoes. Area estimada pela area total do talhao; confirmar area e data de plantio.'
FROM talhoes t WHERE trim(t.plantacao)<>'' AND NOT EXISTS (SELECT 1 FROM producoes p WHERE p.codigo_talhao=t.codigo);
UPDATE talhoes SET plantacao=COALESCE((SELECT group_concat(cultura, ', ') FROM (SELECT DISTINCT cultura FROM producoes WHERE codigo_talhao=talhoes.codigo AND status='EM_ANDAMENTO' ORDER BY cultura)), '');
CREATE TRIGGER IF NOT EXISTS trg_producoes_plantacao_insert AFTER INSERT ON producoes BEGIN UPDATE talhoes SET plantacao=COALESCE((SELECT group_concat(cultura, ', ') FROM (SELECT DISTINCT cultura FROM producoes WHERE codigo_talhao=talhoes.codigo AND status='EM_ANDAMENTO' ORDER BY cultura)), '') WHERE codigo=NEW.codigo_talhao; END;
CREATE TRIGGER IF NOT EXISTS trg_producoes_plantacao_update AFTER UPDATE ON producoes BEGIN UPDATE talhoes SET plantacao=COALESCE((SELECT group_concat(cultura, ', ') FROM (SELECT DISTINCT cultura FROM producoes WHERE codigo_talhao=talhoes.codigo AND status='EM_ANDAMENTO' ORDER BY cultura)), '') WHERE codigo IN (OLD.codigo_talhao,NEW.codigo_talhao); END;
CREATE TRIGGER IF NOT EXISTS trg_producoes_plantacao_delete AFTER DELETE ON producoes BEGIN UPDATE talhoes SET plantacao=COALESCE((SELECT group_concat(cultura, ', ') FROM (SELECT DISTINCT cultura FROM producoes WHERE codigo_talhao=talhoes.codigo AND status='EM_ANDAMENTO' ORDER BY cultura)), '') WHERE codigo=OLD.codigo_talhao; END;
)SQL";
        if (!adicionarColunaSeNecessario(db, "pragas", "imagem_credito", "TEXT NOT NULL DEFAULT ''") ||
            !executarSql(db, sql) || !registrarVersao(db, 9) || !executarSql(db, "COMMIT;")) {
            executarSql(db, "ROLLBACK;");
            return false;
        }
    }
    if (obterVersaoSchema(db) < 10) {
        if (!executarSql(db, "BEGIN IMMEDIATE;")) return false;
        if (!adicionarColunaSeNecessario(db,"alertas_persistidos","expirado","INTEGER NOT NULL DEFAULT 0") ||
            !adicionarColunaSeNecessario(db,"alertas_persistidos","validade","TEXT") ||
            !adicionarColunaSeNecessario(db,"alertas_persistidos","estado","TEXT NOT NULL DEFAULT 'NOVO'") ||
            !executarSql(db,R"SQL(
CREATE TABLE IF NOT EXISTS culturas (id INTEGER PRIMARY KEY, nome TEXT NOT NULL COLLATE NOCASE UNIQUE, descricao TEXT NOT NULL DEFAULT '');
CREATE TABLE IF NOT EXISTS cultivares (id INTEGER PRIMARY KEY, cultura_id INTEGER NOT NULL REFERENCES culturas(id), nome TEXT NOT NULL, descricao TEXT NOT NULL DEFAULT '', UNIQUE(cultura_id,nome));
CREATE TABLE IF NOT EXISTS safras (id INTEGER PRIMARY KEY, nome TEXT NOT NULL UNIQUE, inicio TEXT NOT NULL, fim TEXT NOT NULL CHECK(fim>=inicio));
CREATE TABLE IF NOT EXISTS producao_detalhes (id INTEGER PRIMARY KEY, producao_id INTEGER NOT NULL UNIQUE REFERENCES producoes(id) ON DELETE CASCADE, cultivar_id INTEGER REFERENCES cultivares(id), safra_id INTEGER REFERENCES safras(id), sistema TEXT NOT NULL DEFAULT '', fase TEXT NOT NULL DEFAULT '', produtividade_prevista REAL CHECK(produtividade_prevista>=0), produtividade_real REAL CHECK(produtividade_real>=0));
CREATE TABLE IF NOT EXISTS praga_detalhes (id INTEGER PRIMARY KEY, praga_id INTEGER NOT NULL UNIQUE REFERENCES pragas(codigo) ON DELETE CASCADE, nome_cientifico TEXT NOT NULL DEFAULT '', categoria TEXT NOT NULL DEFAULT '', sintomas TEXT NOT NULL DEFAULT '', monitoramento TEXT NOT NULL DEFAULT '', condicoes TEXT NOT NULL DEFAULT '', manejo TEXT NOT NULL DEFAULT '', fonte TEXT NOT NULL DEFAULT '');
CREATE TABLE IF NOT EXISTS cultura_praga (id INTEGER PRIMARY KEY, cultura_id INTEGER NOT NULL REFERENCES culturas(id), praga_id INTEGER NOT NULL REFERENCES pragas(codigo), fonte TEXT NOT NULL, UNIQUE(cultura_id,praga_id));
CREATE TABLE IF NOT EXISTS monitoramentos (id INTEGER PRIMARY KEY, producao_id INTEGER NOT NULL REFERENCES producoes(id), praga_id INTEGER NOT NULL REFERENCES pragas(codigo), data TEXT NOT NULL, infestacao REAL NOT NULL CHECK(infestacao BETWEEN 0 AND 100), metodo TEXT NOT NULL, controle TEXT NOT NULL DEFAULT 'NAO_INFORMADO' CHECK(controle IN ('NAO_INFORMADO','NAO_REALIZADO','REALIZADO')), observacao TEXT NOT NULL DEFAULT '');
CREATE TABLE IF NOT EXISTS tratamentos (id INTEGER PRIMARY KEY, ocorrencia_id INTEGER NOT NULL REFERENCES ocorrencias_pragas(codigo), data TEXT NOT NULL, etapa TEXT NOT NULL CHECK(etapa IN ('AVALIACAO','PLANEJAMENTO','EXECUCAO','REAVALIACAO','ENCERRAMENTO')), responsavel TEXT NOT NULL, descricao TEXT NOT NULL, eficacia REAL CHECK(eficacia BETWEEN 0 AND 100));
CREATE TABLE IF NOT EXISTS caderno_campo (id INTEGER PRIMARY KEY, producao_id INTEGER NOT NULL REFERENCES producoes(id), data TEXT NOT NULL, atividade TEXT NOT NULL, responsavel TEXT NOT NULL, observacao TEXT NOT NULL DEFAULT '');
CREATE TABLE IF NOT EXISTS irrigacoes (id INTEGER PRIMARY KEY, producao_id INTEGER NOT NULL REFERENCES producoes(id), data TEXT NOT NULL, lamina_mm REAL NOT NULL CHECK(lamina_mm>=0), observacao TEXT NOT NULL DEFAULT '');
CREATE TABLE IF NOT EXISTS analises_solo (id INTEGER PRIMARY KEY, talhao_id INTEGER NOT NULL REFERENCES talhoes(codigo), data TEXT NOT NULL, ph REAL CHECK(ph BETWEEN 0 AND 14), laboratorio TEXT NOT NULL, resultado TEXT NOT NULL);
CREATE TABLE IF NOT EXISTS insumos (id INTEGER PRIMARY KEY, nome TEXT NOT NULL UNIQUE, unidade TEXT NOT NULL, descricao TEXT NOT NULL DEFAULT '');
CREATE TABLE IF NOT EXISTS movimentos_insumos (id INTEGER PRIMARY KEY, insumo_id INTEGER NOT NULL REFERENCES insumos(id), producao_id INTEGER REFERENCES producoes(id), data TEXT NOT NULL, tipo TEXT NOT NULL CHECK(tipo IN ('ENTRADA','SAIDA')), quantidade REAL NOT NULL CHECK(quantidade>0));
CREATE TABLE IF NOT EXISTS colheitas (id INTEGER PRIMARY KEY, producao_id INTEGER NOT NULL REFERENCES producoes(id), data TEXT NOT NULL, quantidade_kg REAL NOT NULL CHECK(quantidade_kg>0), observacao TEXT NOT NULL DEFAULT '');
CREATE TABLE IF NOT EXISTS financeiro (id INTEGER PRIMARY KEY, producao_id INTEGER REFERENCES producoes(id), data TEXT NOT NULL, tipo TEXT NOT NULL CHECK(tipo IN ('RECEITA','DESPESA')), valor REAL NOT NULL CHECK(valor>0), descricao TEXT NOT NULL);
CREATE TABLE IF NOT EXISTS maquinas (id INTEGER PRIMARY KEY, nome TEXT NOT NULL, identificacao TEXT NOT NULL UNIQUE, observacao TEXT NOT NULL DEFAULT '');
CREATE TABLE IF NOT EXISTS manutencoes (id INTEGER PRIMARY KEY, maquina_id INTEGER NOT NULL REFERENCES maquinas(id), data TEXT NOT NULL, descricao TEXT NOT NULL, custo REAL CHECK(custo>=0));
CREATE TABLE IF NOT EXISTS talhao_geometria (id INTEGER PRIMARY KEY, talhao_id INTEGER NOT NULL UNIQUE REFERENCES talhoes(codigo) ON DELETE CASCADE, geojson TEXT NOT NULL, area_ha REAL NOT NULL CHECK(area_ha>0));
CREATE TABLE IF NOT EXISTS clima_amostras (id INTEGER PRIMARY KEY, codigo_talhao INTEGER NOT NULL REFERENCES talhoes(codigo), latitude REAL NOT NULL, longitude REAL NOT NULL, instante TEXT NOT NULL, temperatura REAL NOT NULL, umidade REAL NOT NULL, precipitacao REAL NOT NULL, vento REAL NOT NULL, origem TEXT NOT NULL DEFAULT 'OPEN_METEO_MODELO', UNIQUE(codigo_talhao,latitude,longitude,instante));
CREATE TABLE IF NOT EXISTS clima_previsoes (id INTEGER PRIMARY KEY, codigo_talhao INTEGER NOT NULL REFERENCES talhoes(codigo), latitude REAL NOT NULL, longitude REAL NOT NULL, emitido_em TEXT NOT NULL, data TEXT NOT NULL, temp_min REAL NOT NULL, temp_max REAL NOT NULL, umid_min REAL NOT NULL, umid_max REAL NOT NULL, chuva REAL NOT NULL, prob_chuva REAL NOT NULL, vento REAL NOT NULL, UNIQUE(codigo_talhao,latitude,longitude,emitido_em,data));
CREATE TABLE IF NOT EXISTS risco_historico (id INTEGER PRIMARY KEY, codigo_talhao INTEGER NOT NULL REFERENCES talhoes(codigo), emitido_em TEXT NOT NULL, data TEXT NOT NULL, percentual REAL NOT NULL CHECK(percentual BETWEEN 0 AND 100), modelo TEXT NOT NULL, UNIQUE(codigo_talhao,emitido_em,data,modelo));
CREATE TABLE IF NOT EXISTS evidencias_ocorrencia (id INTEGER PRIMARY KEY, ocorrencia_id INTEGER NOT NULL REFERENCES ocorrencias_pragas(codigo), data TEXT NOT NULL, latitude REAL CHECK(latitude BETWEEN -90 AND 90), longitude REAL CHECK(longitude BETWEEN -180 AND 180), imagem TEXT NOT NULL DEFAULT '', descricao TEXT NOT NULL DEFAULT '', CHECK((latitude IS NULL)=(longitude IS NULL)));
CREATE TABLE IF NOT EXISTS indices_vegetacao (id INTEGER PRIMARY KEY, talhao_id INTEGER NOT NULL REFERENCES talhoes(codigo), data TEXT NOT NULL, vermelho REAL NOT NULL CHECK(vermelho BETWEEN 0 AND 1), infravermelho REAL NOT NULL CHECK(infravermelho BETWEEN 0 AND 1), ndvi REAL NOT NULL CHECK(ndvi BETWEEN -1 AND 1), fonte TEXT NOT NULL);
CREATE TABLE IF NOT EXISTS risco_detalhado_historico (id INTEGER PRIMARY KEY, producao_id INTEGER NOT NULL REFERENCES producoes(id), praga_id INTEGER NOT NULL REFERENCES pragas(codigo), emitido_em TEXT NOT NULL, data TEXT NOT NULL, indice REAL NOT NULL CHECK(indice BETWEEN 0 AND 100), fonte TEXT NOT NULL, UNIQUE(producao_id,praga_id,emitido_em,data));
CREATE TABLE IF NOT EXISTS perfis_risco (id INTEGER PRIMARY KEY, cultura_id INTEGER NOT NULL REFERENCES culturas(id), praga_id INTEGER NOT NULL REFERENCES pragas(codigo), fase TEXT NOT NULL, temp_min REAL NOT NULL, temp_max REAL NOT NULL CHECK(temp_max>=temp_min), umidade_min REAL NOT NULL CHECK(umidade_min BETWEEN 0 AND 100), chuva_min REAL NOT NULL CHECK(chuva_min>=0), suscetibilidade REAL NOT NULL CHECK(suscetibilidade BETWEEN 0 AND 100), fase_risco REAL NOT NULL CHECK(fase_risco BETWEEN 0 AND 100), fonte TEXT NOT NULL, UNIQUE(cultura_id,praga_id,fase));
CREATE TABLE IF NOT EXISTS sensores (id INTEGER PRIMARY KEY, talhao_id INTEGER NOT NULL REFERENCES talhoes(codigo), instante TEXT NOT NULL, sensor TEXT NOT NULL, variavel TEXT NOT NULL, valor REAL NOT NULL, unidade TEXT NOT NULL, origem TEXT NOT NULL);
CREATE TABLE IF NOT EXISTS auditoria_api (id INTEGER PRIMARY KEY, usuario_id INTEGER, usuario TEXT NOT NULL, metodo TEXT NOT NULL, rota TEXT NOT NULL, data_hora TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP);
CREATE INDEX IF NOT EXISTS idx_clima_amostras_data ON clima_amostras(codigo_talhao,instante);
CREATE INDEX IF NOT EXISTS idx_previsao_data ON clima_previsoes(codigo_talhao,data);
UPDATE producoes SET cultura='Café' WHERE lower(trim(cultura))='cafe';
INSERT OR IGNORE INTO culturas(nome) SELECT DISTINCT trim(cultura) FROM producoes WHERE trim(cultura)<>'';
CREATE TRIGGER IF NOT EXISTS cultura_producao_insert AFTER INSERT ON producoes BEGIN INSERT OR IGNORE INTO culturas(nome) VALUES(trim(NEW.cultura)); END;
CREATE TRIGGER IF NOT EXISTS cultura_producao_update AFTER UPDATE OF cultura ON producoes BEGIN INSERT OR IGNORE INTO culturas(nome) VALUES(trim(NEW.cultura)); END;
CREATE TRIGGER IF NOT EXISTS area_producao_insert BEFORE INSERT ON producoes WHEN NEW.status='EM_ANDAMENTO' AND (NEW.area+(SELECT COALESCE(sum(area),0) FROM producoes WHERE codigo_talhao=NEW.codigo_talhao AND status='EM_ANDAMENTO'))>(SELECT area+0.0000001 FROM talhoes WHERE codigo=NEW.codigo_talhao) BEGIN SELECT RAISE(ABORT,'Soma das areas ativas ultrapassa a area do talhao'); END;
CREATE TRIGGER IF NOT EXISTS area_producao_update BEFORE UPDATE OF area,codigo_talhao,status ON producoes WHEN NEW.status='EM_ANDAMENTO' AND (NEW.area+(SELECT COALESCE(sum(area),0) FROM producoes WHERE codigo_talhao=NEW.codigo_talhao AND status='EM_ANDAMENTO' AND id<>OLD.id))>(SELECT area+0.0000001 FROM talhoes WHERE codigo=NEW.codigo_talhao) BEGIN SELECT RAISE(ABORT,'Soma das areas ativas ultrapassa a area do talhao'); END;
CREATE TRIGGER IF NOT EXISTS area_talhao_update BEFORE UPDATE OF area ON talhoes WHEN NEW.area+0.0000001<(SELECT COALESCE(sum(area),0) FROM producoes WHERE codigo_talhao=OLD.codigo AND status='EM_ANDAMENTO') BEGIN SELECT RAISE(ABORT,'Area inferior a soma das producoes ativas'); END;
CREATE TRIGGER IF NOT EXISTS estoque_insert BEFORE INSERT ON movimentos_insumos WHEN NEW.tipo='SAIDA' AND NEW.quantidade>(SELECT COALESCE(sum(CASE tipo WHEN 'ENTRADA' THEN quantidade ELSE -quantidade END),0) FROM movimentos_insumos WHERE insumo_id=NEW.insumo_id) BEGIN SELECT RAISE(ABORT,'Saldo de insumo insuficiente'); END;
CREATE TRIGGER IF NOT EXISTS estoque_update BEFORE UPDATE ON movimentos_insumos WHEN (SELECT COALESCE(sum(CASE tipo WHEN 'ENTRADA' THEN quantidade ELSE -quantidade END),0) FROM movimentos_insumos WHERE insumo_id=NEW.insumo_id AND id<>OLD.id)+(CASE NEW.tipo WHEN 'ENTRADA' THEN NEW.quantidade ELSE -NEW.quantidade END)<0 OR (NEW.insumo_id<>OLD.insumo_id AND (SELECT COALESCE(sum(CASE tipo WHEN 'ENTRADA' THEN quantidade ELSE -quantidade END),0) FROM movimentos_insumos WHERE insumo_id=OLD.insumo_id AND id<>OLD.id)<0) BEGIN SELECT RAISE(ABORT,'Saldo de insumo insuficiente'); END;
CREATE TRIGGER IF NOT EXISTS estoque_delete BEFORE DELETE ON movimentos_insumos WHEN (SELECT COALESCE(sum(CASE tipo WHEN 'ENTRADA' THEN quantidade ELSE -quantidade END),0) FROM movimentos_insumos WHERE insumo_id=OLD.insumo_id AND id<>OLD.id)<0 BEGIN SELECT RAISE(ABORT,'Saldo de insumo insuficiente'); END;
CREATE TRIGGER IF NOT EXISTS cultura_nome_update AFTER UPDATE OF nome ON culturas WHEN OLD.nome<>NEW.nome BEGIN UPDATE producoes SET cultura=NEW.nome WHERE cultura=OLD.nome COLLATE NOCASE; END;
CREATE TRIGGER IF NOT EXISTS cultura_delete BEFORE DELETE ON culturas WHEN EXISTS(SELECT 1 FROM producoes WHERE cultura=OLD.nome COLLATE NOCASE) BEGIN SELECT RAISE(ABORT,'Cultura vinculada a producao'); END;
CREATE TRIGGER IF NOT EXISTS detalhes_cultivar_insert BEFORE INSERT ON producao_detalhes WHEN NEW.cultivar_id IS NOT NULL AND NOT EXISTS(SELECT 1 FROM cultivares v JOIN culturas c ON c.id=v.cultura_id JOIN producoes p ON p.cultura=c.nome COLLATE NOCASE WHERE v.id=NEW.cultivar_id AND p.id=NEW.producao_id) BEGIN SELECT RAISE(ABORT,'Cultivar nao pertence a cultura da producao'); END;
CREATE TRIGGER IF NOT EXISTS detalhes_cultivar_update BEFORE UPDATE ON producao_detalhes WHEN NEW.cultivar_id IS NOT NULL AND NOT EXISTS(SELECT 1 FROM cultivares v JOIN culturas c ON c.id=v.cultura_id JOIN producoes p ON p.cultura=c.nome COLLATE NOCASE WHERE v.id=NEW.cultivar_id AND p.id=NEW.producao_id) BEGIN SELECT RAISE(ABORT,'Cultivar nao pertence a cultura da producao'); END;
CREATE TRIGGER IF NOT EXISTS producao_cultivar_update BEFORE UPDATE OF cultura ON producoes WHEN EXISTS(SELECT 1 FROM producao_detalhes d JOIN cultivares v ON v.id=d.cultivar_id JOIN culturas c ON c.id=v.cultura_id WHERE d.producao_id=OLD.id AND c.nome<>NEW.cultura COLLATE NOCASE) BEGIN SELECT RAISE(ABORT,'Altere o cultivar antes de mudar a cultura'); END;
CREATE TRIGGER IF NOT EXISTS revogar_sessoes AFTER UPDATE OF senha_hash,senha_salt,perfil,ativo ON usuarios WHEN OLD.senha_hash<>NEW.senha_hash OR OLD.senha_salt<>NEW.senha_salt OR OLD.perfil<>NEW.perfil OR OLD.ativo<>NEW.ativo BEGIN DELETE FROM sessoes WHERE usuario_id=NEW.id; END;
CREATE VIEW IF NOT EXISTS clima_relatorio AS SELECT id,codigo_talhao,temperatura,umidade,data,hora FROM clima UNION ALL SELECT -id,codigo_talhao,temperatura,umidade,substr(instante,9,2)||'/'||substr(instante,6,2)||'/'||substr(instante,1,4),substr(instante,12,5) FROM clima_amostras;
UPDATE producoes SET data_plantio=substr(data_plantio,7,4)||'-'||substr(data_plantio,4,2)||'-'||substr(data_plantio,1,2) WHERE data_plantio GLOB '[0-9][0-9]/[0-9][0-9]/[0-9][0-9][0-9][0-9]';
UPDATE producoes SET data_colheita_prevista=substr(data_colheita_prevista,7,4)||'-'||substr(data_colheita_prevista,4,2)||'-'||substr(data_colheita_prevista,1,2) WHERE data_colheita_prevista GLOB '[0-9][0-9]/[0-9][0-9]/[0-9][0-9][0-9][0-9]';
UPDATE producoes SET data_colheita_real=substr(data_colheita_real,7,4)||'-'||substr(data_colheita_real,4,2)||'-'||substr(data_colheita_real,1,2) WHERE data_colheita_real GLOB '[0-9][0-9]/[0-9][0-9]/[0-9][0-9][0-9][0-9]';
UPDATE ocorrencias_pragas SET data=substr(data,7,4)||'-'||substr(data,4,2)||'-'||substr(data,1,2) WHERE data GLOB '[0-9][0-9]/[0-9][0-9]/[0-9][0-9][0-9][0-9]';
UPDATE alertas_persistidos SET estado=CASE WHEN lido=1 THEN 'VISUALIZADO' ELSE 'NOVO' END;
UPDATE alertas_persistidos SET expirado=1,estado='EXPIRADO' WHERE tipo IN ('CLIMA','RISCO');
)SQL") || !registrarVersao(db,10) || !executarSql(db,"COMMIT;")) { executarSql(db,"ROLLBACK;"); return false; }
    }
    return true;
}
