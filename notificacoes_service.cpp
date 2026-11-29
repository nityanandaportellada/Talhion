#include "notificacoes_service.h"
#include "configuracoes_service.h"
#include "risco_service.h"
#include "meteorologia_service.h"
#include "talhoes_service.h"
#include <sstream>
#include <map>
#include <iomanip>
#include <locale>

namespace {

bool inserir(sqlite3 *db, const std::string &tipo, const std::string &severidade, const std::string &titulo, const std::string &mensagem, int codigoTalhao, int idProducao, const std::string &chave, const std::string &validade = "")
{
    sqlite3_stmt *stmt = nullptr;
    const char *sql = "INSERT INTO alertas_persistidos(tipo,severidade,titulo,mensagem,codigo_talhao,id_producao,chave_origem,validade) VALUES(?,?,?,?,?,?,?,NULLIF(?,'')) ON CONFLICT(chave_origem) DO UPDATE SET mensagem=excluded.mensagem,severidade=excluded.severidade,validade=excluded.validade,expirado=CASE WHEN estado='EXPIRADO' THEN 1 ELSE 0 END;";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;
    sqlite3_bind_text(stmt,1,tipo.c_str(),-1,SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt,2,severidade.c_str(),-1,SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt,3,titulo.c_str(),-1,SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt,4,mensagem.c_str(),-1,SQLITE_TRANSIENT);
    if (codigoTalhao > 0) sqlite3_bind_int(stmt,5,codigoTalhao); else sqlite3_bind_null(stmt,5);
    if (idProducao > 0) sqlite3_bind_int(stmt,6,idProducao); else sqlite3_bind_null(stmt,6);
    sqlite3_bind_text(stmt,7,chave.c_str(),-1,SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt,8,validade.c_str(),-1,SQLITE_TRANSIENT);
    bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

}

ResultadoOperacao servicoSincronizarNotificacoes(sqlite3 *db)
{
    sqlite3_exec(db,"UPDATE alertas_persistidos SET expirado=1,estado='EXPIRADO' WHERE validade IS NOT NULL AND validade<date('now','localtime');",nullptr,nullptr,nullptr);
    ConfiguracaoDTO c;
    servicoObterConfiguracoes(db,c);

    if (c.alertaRisco) {
        std::vector<RiscoTalhaoDTO> riscos;
        ResultadoOperacao r = servicoListarRiscos(db,riscos);
        if (r.sucesso) for (const auto &risco : riscos) {
            double percentual = risco.percentual;
            if (risco.disponivel && percentual >= 60.0) {
                std::ostringstream chave;
                chave << "RISCO_DIA:" << risco.codigoTalhao << ":" << risco.previsao5Dias.front().data;
                inserir(db,"RISCO", percentual >= 60 ? "ALTO" : "MEDIO", "Risco elevado no talhao", "O talhao " + risco.nomeTalhao + " apresenta risco de " + std::to_string(static_cast<int>(percentual)) + "%.", risco.codigoTalhao,0,chave.str(),risco.previsao5Dias.front().data);
            }
        }
    }

    if (c.alertaPragas) {
        const char *sql = "SELECT o.codigo,o.codigo_talhao,o.id_producao,o.nivel_infestacao,p.nome FROM ocorrencias_pragas o INNER JOIN pragas p ON p.codigo=o.codigo_praga WHERE o.nivel_infestacao>=3;";
        sqlite3_stmt *stmt = nullptr;
        if (sqlite3_prepare_v2(db,sql,-1,&stmt,nullptr)==SQLITE_OK) {
            while (sqlite3_step(stmt)==SQLITE_ROW) {
                int codigo = sqlite3_column_int(stmt,0);
                int talhao = sqlite3_column_int(stmt,1);
                int producao = sqlite3_column_type(stmt,2)==SQLITE_NULL?0:sqlite3_column_int(stmt,2);
                int nivel = sqlite3_column_int(stmt,3);
                std::string praga = reinterpret_cast<const char *>(sqlite3_column_text(stmt,4));
                inserir(db,"PRAGA", nivel>=4?"ALTO":"MEDIO", "Ocorrencia de praga", praga + " registrada com nivel de infestacao " + std::to_string(nivel) + ".", talhao,producao,"PRAGA:"+std::to_string(codigo));
            }
        }
        sqlite3_finalize(stmt);
    }

    if (c.alertaClima) {
        std::vector<TalhaoDTO> talhoes;
        servicoListarTalhoes(db, talhoes);
        std::map<std::pair<double,double>,std::vector<TalhaoDTO>> grupos;
        for(const auto &t:talhoes) if(t.latitude && t.longitude) grupos[{*t.latitude,*t.longitude}].push_back(t);
        for (const auto &[coord,grupo] : grupos) {
        const auto &t=grupo.front(); std::string nomes;
        for(const auto &item:grupo){if(!nomes.empty())nomes+=", ";nomes+=item.nome;}
        std::ostringstream chaveLocal;chaveLocal.imbue(std::locale::classic());chaveLocal<<std::setprecision(17)<<coord.first<<":"<<coord.second;
        PrevisaoMeteorologicaDTO previsao;
        ResultadoOperacao rp = servicoObterPrevisaoTalhao(db, t.codigo, previsao);
        if (rp.sucesso) {
            for (const auto &dia : previsao.dias) {
                const bool temperaturaCritica = dia.temperaturaMaxima > 35.0 || dia.temperaturaMinima < 5.0;
                const bool umidadeAlta = dia.umidadeMaxima > 85.0;
                const bool chuvaForte = dia.probabilidadePrecipitacao >= 70.0 || dia.precipitacao >= 20.0;

                if (!temperaturaCritica && !umidadeAlta && !chuvaForte) continue;

                std::ostringstream msg;
                msg << "Talhoes " << nomes << ": previsao para " << dia.data << ": "
                    << "temperatura " << dia.temperaturaMinima << " a " << dia.temperaturaMaxima << " C, "
                    << "umidade maxima " << dia.umidadeMaxima << "%, "
                    << "chuva " << dia.precipitacao << " mm (" << dia.probabilidadePrecipitacao << "%).";

                std::string severidade = (temperaturaCritica || dia.precipitacao >= 30.0) ? "ALTO" : "MEDIO";
                inserir(
                    db,
                    "CLIMA",
                    severidade,
                    "Previsao climatica de atencao",
                    msg.str(),
                    0,
                    0,
                    "CLIMA_LOCAL:" + chaveLocal.str() + ":" + dia.data, dia.data
                );
            }
        }
    }

    }
    return {true,"Alertas sincronizados com sucesso."};
}

ResultadoOperacao servicoListarNotificacoes(sqlite3 *db, std::vector<NotificacaoDTO> &alertas, bool somenteNaoLidos)
{
    alertas.clear();
    servicoSincronizarNotificacoes(db);
    sqlite3_stmt *stmt=nullptr;
    std::string sql="SELECT id,tipo,severidade,titulo,mensagem,codigo_talhao,id_producao,lido,criado_em,estado FROM alertas_persistidos WHERE expirado=0 AND estado<>'RESOLVIDO'";
    if (somenteNaoLidos) sql += " AND lido=0";
    sql += " ORDER BY CASE severidade WHEN 'CRITICO' THEN 0 WHEN 'ALTO' THEN 1 ELSE 2 END,id DESC;";
    if (sqlite3_prepare_v2(db,sql.c_str(),-1,&stmt,nullptr)!=SQLITE_OK) return {false,sqlite3_errmsg(db)};
    while(sqlite3_step(stmt)==SQLITE_ROW){
        NotificacaoDTO a; a.id=sqlite3_column_int(stmt,0); a.tipo=reinterpret_cast<const char*>(sqlite3_column_text(stmt,1)); a.severidade=reinterpret_cast<const char*>(sqlite3_column_text(stmt,2)); a.titulo=reinterpret_cast<const char*>(sqlite3_column_text(stmt,3)); a.mensagem=reinterpret_cast<const char*>(sqlite3_column_text(stmt,4)); a.codigoTalhao=sqlite3_column_type(stmt,5)==SQLITE_NULL?0:sqlite3_column_int(stmt,5); a.idProducao=sqlite3_column_type(stmt,6)==SQLITE_NULL?0:sqlite3_column_int(stmt,6); a.lido=sqlite3_column_int(stmt,7)!=0; const unsigned char *cr=sqlite3_column_text(stmt,8); a.criadoEm=cr?reinterpret_cast<const char*>(cr):""; a.estado=reinterpret_cast<const char*>(sqlite3_column_text(stmt,9)); alertas.push_back(a);
    }
    sqlite3_finalize(stmt); return {true,"Alertas consultados com sucesso."};
}

ResultadoOperacao servicoMarcarNotificacaoLida(sqlite3 *db,int id)
{
    sqlite3_stmt *stmt=nullptr; if(sqlite3_prepare_v2(db,"UPDATE alertas_persistidos SET lido=1,estado=CASE WHEN estado='NOVO' THEN 'VISUALIZADO' ELSE estado END WHERE id=?;",-1,&stmt,nullptr)!=SQLITE_OK) return {false,sqlite3_errmsg(db)}; sqlite3_bind_int(stmt,1,id); bool ok=sqlite3_step(stmt)==SQLITE_DONE; sqlite3_finalize(stmt); return {ok,ok?"Alerta marcado como lido.":sqlite3_errmsg(db)};
}

ResultadoOperacao servicoMarcarTodasNotificacoesLidas(sqlite3 *db)
{
    char *erro=nullptr; bool ok=sqlite3_exec(db,"UPDATE alertas_persistidos SET lido=1,estado=CASE WHEN estado='NOVO' THEN 'VISUALIZADO' ELSE estado END WHERE expirado=0;",nullptr,nullptr,&erro)==SQLITE_OK; std::string msg=ok?"Todos os alertas foram marcados como lidos.":(erro?erro:"Erro."); sqlite3_free(erro); return {ok,msg};
}

ResultadoOperacao servicoAlterarEstadoNotificacao(sqlite3 *db,int id,const std::string &estado){
 if(estado!="NOVO"&&estado!="VISUALIZADO"&&estado!="EM_TRATAMENTO"&&estado!="RESOLVIDO")return {false,"Estado invalido."};
 sqlite3_stmt*s=nullptr;if(sqlite3_prepare_v2(db,"UPDATE alertas_persistidos SET estado=?,lido=CASE WHEN ?='NOVO' THEN 0 ELSE 1 END WHERE id=? AND expirado=0",-1,&s,nullptr)!=SQLITE_OK)return {false,sqlite3_errmsg(db)};
 sqlite3_bind_text(s,1,estado.c_str(),-1,SQLITE_TRANSIENT);sqlite3_bind_text(s,2,estado.c_str(),-1,SQLITE_TRANSIENT);sqlite3_bind_int(s,3,id);bool ok=sqlite3_step(s)==SQLITE_DONE&&sqlite3_changes(db)>0;sqlite3_finalize(s);return {ok,ok?"Estado atualizado.":"Alerta nao encontrado ou expirado."};
}
