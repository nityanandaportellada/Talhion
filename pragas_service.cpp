//Modulo responsavel pelas regras de negocio e acesso aos dados de pragas e ocorrencias sem utilizar printf ou scanf

#include "pragas_service.h"
#include "datas_agricolas.h"
#include "talhoes_service.h"
#include "producoes_service.h"
#include <string>

namespace {

ResultadoOperacao validarPraga(const PragaDTO &praga)
{
    if (praga.codigo <= 0) return {false,"O codigo da praga deve ser maior que zero."};
    if (praga.nome.empty()) return {false,"O nome da praga e obrigatorio."};
    if (praga.descricao.empty()) return {false,"A descricao da praga e obrigatoria."};
    if (praga.nivelRisco < 1 || praga.nivelRisco > 4) return {false,"O nivel de risco da praga deve estar entre 1 e 4."};
    if (praga.imagemCredito.size() > 4096) return {false,"Credito da imagem muito longo."};
    if (!praga.imagem.empty()) {
        const std::string &img=praga.imagem;
        const auto pos=img.find(',');
        if (pos==std::string::npos || img.size()>2796250) return {false,"Imagem invalida ou acima de 2 MiB."};
        const auto tipo=img.substr(0,pos);
        const auto dados=img.substr(pos+1);
        const bool assinatura=(tipo=="data:image/jpeg;base64" && dados.rfind("/9j/",0)==0) ||
            (tipo=="data:image/png;base64" && dados.rfind("iVBORw0KGgo",0)==0) ||
            (tipo=="data:image/webp;base64" && dados.rfind("UklGR",0)==0 && dados.size()>16 && dados.substr(12,4)=="RUJQ");
        const auto padding=dados.find('=');
        if (!assinatura || dados.size()%4 || dados.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=")!=std::string::npos ||
            (padding!=std::string::npos && (dados.size()-padding>2 || dados.find_first_not_of('=',padding)!=std::string::npos)))
            return {false,"Use uma imagem JPEG, PNG ou WebP valida."};
    }
    return {true,"Dados validos."};
}

ResultadoOperacao validarOcorrencia(sqlite3 *db,const OcorrenciaPragaDTO &o)
{
    if (o.codigo <= 0) return {false,"O codigo da ocorrencia deve ser maior que zero."};
    PragaDTO praga; if(!servicoBuscarPraga(db,o.codigoPraga,praga).sucesso) return {false,"A praga informada nao existe."};
    TalhaoDTO talhao; if(!servicoBuscarTalhao(db,o.codigoTalhao,talhao).sucesso) return {false,"O talhao informado nao existe."};
    if(o.idProducao>0){ ProducaoDTO p; ResultadoOperacao rp=servicoBuscarProducao(db,o.idProducao,p); if(!rp.sucesso) return {false,"A producao informada nao existe."}; if(p.codigoTalhao!=o.codigoTalhao) return {false,"A producao informada nao pertence ao talhao selecionado."}; }
    if(o.nivelInfestacao<1||o.nivelInfestacao>4) return {false,"O nivel de infestacao deve estar entre 1 e 4."};
    double limite=talhao.area;
    if(o.idProducao>0){ ProducaoDTO p; servicoBuscarProducao(db,o.idProducao,p); limite=p.area; }
    if(o.areaAfetada<=0||o.areaAfetada>limite) return {false,"A area afetada deve ser maior que zero e nao pode ultrapassar a area disponivel."};
    if(dataIso(o.data).empty()) return {false,"A data da ocorrencia e obrigatoria."};
    return {true,"Dados validos."};
}

}

ResultadoOperacao servicoCadastrarPraga(sqlite3 *db,const PragaDTO &praga)
{
    ResultadoOperacao v=validarPraga(praga); if(!v.sucesso) return v;
    PragaDTO existente; if(servicoBuscarPraga(db,praga.codigo,existente).sucesso) return {false,"Ja existe uma praga com este codigo."};
    sqlite3_stmt *stmt=nullptr; const char *sql="INSERT INTO pragas(codigo,nome,descricao,nivel_risco,imagem,imagem_credito) VALUES(?,?,?,?,?,?);";
    if(sqlite3_prepare_v2(db,sql,-1,&stmt,nullptr)!=SQLITE_OK) return {false,sqlite3_errmsg(db)};
    sqlite3_bind_int(stmt,1,praga.codigo); sqlite3_bind_text(stmt,2,praga.nome.c_str(),-1,SQLITE_TRANSIENT); sqlite3_bind_text(stmt,3,praga.descricao.c_str(),-1,SQLITE_TRANSIENT); sqlite3_bind_int(stmt,4,praga.nivelRisco); sqlite3_bind_text(stmt,5,praga.imagem.c_str(),-1,SQLITE_TRANSIENT); sqlite3_bind_text(stmt,6,praga.imagemCredito.c_str(),-1,SQLITE_TRANSIENT);
    bool ok=sqlite3_step(stmt)==SQLITE_DONE; sqlite3_finalize(stmt); return {ok,ok?"Praga cadastrada com sucesso.":sqlite3_errmsg(db)};
}

ResultadoOperacao servicoEditarPraga(sqlite3 *db,const PragaDTO &praga)
{
    ResultadoOperacao v=validarPraga(praga); if(!v.sucesso) return v; PragaDTO ex; if(!servicoBuscarPraga(db,praga.codigo,ex).sucesso) return {false,"Praga nao encontrada."};
    sqlite3_stmt *stmt=nullptr; const char *sql="UPDATE pragas SET nome=?,descricao=?,nivel_risco=?,imagem=?,imagem_credito=? WHERE codigo=?;"; if(sqlite3_prepare_v2(db,sql,-1,&stmt,nullptr)!=SQLITE_OK) return {false,sqlite3_errmsg(db)};
    sqlite3_bind_text(stmt,1,praga.nome.c_str(),-1,SQLITE_TRANSIENT); sqlite3_bind_text(stmt,2,praga.descricao.c_str(),-1,SQLITE_TRANSIENT); sqlite3_bind_int(stmt,3,praga.nivelRisco); sqlite3_bind_text(stmt,4,praga.imagem.c_str(),-1,SQLITE_TRANSIENT); sqlite3_bind_text(stmt,5,praga.imagemCredito.c_str(),-1,SQLITE_TRANSIENT); sqlite3_bind_int(stmt,6,praga.codigo);
    bool ok=sqlite3_step(stmt)==SQLITE_DONE; sqlite3_finalize(stmt); return {ok,ok?"Praga editada com sucesso.":sqlite3_errmsg(db)};
}

ResultadoOperacao servicoBuscarPraga(sqlite3 *db,int codigo,PragaDTO &praga)
{
    sqlite3_stmt *stmt=nullptr; if(sqlite3_prepare_v2(db,"SELECT codigo,nome,descricao,nivel_risco,COALESCE(imagem,''),COALESCE(imagem_credito,'') FROM pragas WHERE codigo=?;",-1,&stmt,nullptr)!=SQLITE_OK) return {false,sqlite3_errmsg(db)};
    sqlite3_bind_int(stmt,1,codigo); if(sqlite3_step(stmt)!=SQLITE_ROW){sqlite3_finalize(stmt);return {false,"Praga nao encontrada."};}
    praga.codigo=sqlite3_column_int(stmt,0); praga.nome=reinterpret_cast<const char*>(sqlite3_column_text(stmt,1)); praga.descricao=reinterpret_cast<const char*>(sqlite3_column_text(stmt,2)); praga.nivelRisco=sqlite3_column_int(stmt,3); praga.imagem=reinterpret_cast<const char*>(sqlite3_column_text(stmt,4)); praga.imagemCredito=reinterpret_cast<const char*>(sqlite3_column_text(stmt,5)); sqlite3_finalize(stmt); return {true,"Praga encontrada."};
}

ResultadoOperacao servicoListarPragas(sqlite3 *db,std::vector<PragaDTO> &pragas)
{
    pragas.clear(); sqlite3_stmt *stmt=nullptr; if(sqlite3_prepare_v2(db,"SELECT codigo,nome,descricao,nivel_risco,COALESCE(imagem,''),COALESCE(imagem_credito,'') FROM pragas ORDER BY codigo;",-1,&stmt,nullptr)!=SQLITE_OK) return {false,sqlite3_errmsg(db)};
    while(sqlite3_step(stmt)==SQLITE_ROW){PragaDTO p; p.codigo=sqlite3_column_int(stmt,0); p.nome=reinterpret_cast<const char*>(sqlite3_column_text(stmt,1)); p.descricao=reinterpret_cast<const char*>(sqlite3_column_text(stmt,2)); p.nivelRisco=sqlite3_column_int(stmt,3); p.imagem=reinterpret_cast<const char*>(sqlite3_column_text(stmt,4)); p.imagemCredito=reinterpret_cast<const char*>(sqlite3_column_text(stmt,5)); pragas.push_back(p);} sqlite3_finalize(stmt); return {true,"Pragas consultadas com sucesso."};
}

ResultadoOperacao servicoExcluirPraga(sqlite3 *db,int codigo)
{
    sqlite3_stmt *stmt=nullptr; if(sqlite3_prepare_v2(db,"SELECT COUNT(*) FROM ocorrencias_pragas WHERE codigo_praga=?;",-1,&stmt,nullptr)!=SQLITE_OK) return {false,sqlite3_errmsg(db)}; sqlite3_bind_int(stmt,1,codigo); int dep=sqlite3_step(stmt)==SQLITE_ROW?sqlite3_column_int(stmt,0):0; sqlite3_finalize(stmt); if(dep>0)return {false,"A praga possui ocorrencias vinculadas e nao pode ser excluida."};
    if (sqlite3_prepare_v2(db, "DELETE FROM pragas WHERE codigo=?;", -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db)};
    }
    sqlite3_bind_int(stmt, 1, codigo);
    bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return {ok, ok ? "Praga excluida com sucesso." : sqlite3_errmsg(db)};
}

ResultadoOperacao servicoCadastrarOcorrencia(sqlite3 *db,const OcorrenciaPragaDTO &o)
{
    ResultadoOperacao v=validarOcorrencia(db,o); if(!v.sucesso)return v; OcorrenciaPragaDTO ex; if(servicoBuscarOcorrencia(db,o.codigo,ex).sucesso)return {false,"Ja existe uma ocorrencia com este codigo."};
    sqlite3_stmt *stmt=nullptr; const char *sql="INSERT INTO ocorrencias_pragas(codigo,codigo_praga,codigo_talhao,id_producao,nivel_infestacao,area_afetada,data) VALUES(?,?,?,?,?,?,?);"; if(sqlite3_prepare_v2(db,sql,-1,&stmt,nullptr)!=SQLITE_OK)return {false,sqlite3_errmsg(db)};
    sqlite3_bind_int(stmt,1,o.codigo); sqlite3_bind_int(stmt,2,o.codigoPraga); sqlite3_bind_int(stmt,3,o.codigoTalhao); if(o.idProducao>0)sqlite3_bind_int(stmt,4,o.idProducao);else sqlite3_bind_null(stmt,4); sqlite3_bind_int(stmt,5,o.nivelInfestacao); sqlite3_bind_double(stmt,6,o.areaAfetada); sqlite3_bind_text(stmt,7,dataIso(o.data).c_str(),-1,SQLITE_TRANSIENT); bool ok=sqlite3_step(stmt)==SQLITE_DONE; sqlite3_finalize(stmt); return {ok,ok?"Ocorrencia cadastrada com sucesso.":sqlite3_errmsg(db)};
}

ResultadoOperacao servicoBuscarOcorrencia(sqlite3 *db,int codigo,OcorrenciaPragaDTO &o)
{
    sqlite3_stmt *stmt=nullptr; const char *sql="SELECT o.codigo,o.codigo_praga,o.codigo_talhao,o.id_producao,o.nivel_infestacao,o.area_afetada,o.data,CASE WHEN p.area>0 THEN (o.area_afetada/p.area)*100 ELSE 0 END FROM ocorrencias_pragas o LEFT JOIN producoes p ON p.id=o.id_producao WHERE o.codigo=?;";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, sqlite3_errmsg(db)};
    }
    sqlite3_bind_int(stmt, 1, codigo);
    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        return {false, "Ocorrencia nao encontrada."};
    }
    o.codigo=sqlite3_column_int(stmt,0);o.codigoPraga=sqlite3_column_int(stmt,1);o.codigoTalhao=sqlite3_column_int(stmt,2);o.idProducao=sqlite3_column_type(stmt,3)==SQLITE_NULL?0:sqlite3_column_int(stmt,3);o.nivelInfestacao=sqlite3_column_int(stmt,4);o.areaAfetada=sqlite3_column_double(stmt,5);o.data=reinterpret_cast<const char*>(sqlite3_column_text(stmt,6));o.incidenciaPercentual=sqlite3_column_double(stmt,7);sqlite3_finalize(stmt);return {true,"Ocorrencia encontrada."};
}

ResultadoOperacao servicoEditarOcorrencia(sqlite3 *db,const OcorrenciaPragaDTO &o)
{
    ResultadoOperacao v=validarOcorrencia(db,o);if(!v.sucesso)return v;OcorrenciaPragaDTO ex;if(!servicoBuscarOcorrencia(db,o.codigo,ex).sucesso)return {false,"Ocorrencia nao encontrada."};
    sqlite3_stmt *stmt=nullptr;const char *sql="UPDATE ocorrencias_pragas SET codigo_praga=?,codigo_talhao=?,id_producao=?,nivel_infestacao=?,area_afetada=?,data=? WHERE codigo=?;";if(sqlite3_prepare_v2(db,sql,-1,&stmt,nullptr)!=SQLITE_OK)return {false,sqlite3_errmsg(db)};
    sqlite3_bind_int(stmt,1,o.codigoPraga);sqlite3_bind_int(stmt,2,o.codigoTalhao);if(o.idProducao>0)sqlite3_bind_int(stmt,3,o.idProducao);else sqlite3_bind_null(stmt,3);sqlite3_bind_int(stmt,4,o.nivelInfestacao);sqlite3_bind_double(stmt,5,o.areaAfetada);sqlite3_bind_text(stmt,6,dataIso(o.data).c_str(),-1,SQLITE_TRANSIENT);sqlite3_bind_int(stmt,7,o.codigo);bool ok=sqlite3_step(stmt)==SQLITE_DONE;sqlite3_finalize(stmt);return {ok,ok?"Ocorrencia editada com sucesso.":sqlite3_errmsg(db)};
}

ResultadoOperacao servicoExcluirOcorrencia(sqlite3 *db,int codigo)
{
    sqlite3_stmt *stmt=nullptr;if(sqlite3_prepare_v2(db,"DELETE FROM ocorrencias_pragas WHERE codigo=?;",-1,&stmt,nullptr)!=SQLITE_OK)return {false,sqlite3_errmsg(db)};sqlite3_bind_int(stmt,1,codigo);bool ok=sqlite3_step(stmt)==SQLITE_DONE;sqlite3_finalize(stmt);return {ok,ok?"Ocorrencia excluida com sucesso.":sqlite3_errmsg(db)};
}

ResultadoOperacao servicoListarOcorrencias(sqlite3 *db,std::vector<OcorrenciaPragaDTO> &ocorrencias)
{
    ocorrencias.clear();sqlite3_stmt *stmt=nullptr;const char *sql="SELECT o.codigo,o.codigo_praga,o.codigo_talhao,o.id_producao,o.nivel_infestacao,o.area_afetada,o.data,CASE WHEN p.area>0 THEN (o.area_afetada/p.area)*100 ELSE 0 END FROM ocorrencias_pragas o LEFT JOIN producoes p ON p.id=o.id_producao ORDER BY o.codigo;";if(sqlite3_prepare_v2(db,sql,-1,&stmt,nullptr)!=SQLITE_OK)return {false,sqlite3_errmsg(db)};
    while(sqlite3_step(stmt)==SQLITE_ROW){OcorrenciaPragaDTO o;o.codigo=sqlite3_column_int(stmt,0);o.codigoPraga=sqlite3_column_int(stmt,1);o.codigoTalhao=sqlite3_column_int(stmt,2);o.idProducao=sqlite3_column_type(stmt,3)==SQLITE_NULL?0:sqlite3_column_int(stmt,3);o.nivelInfestacao=sqlite3_column_int(stmt,4);o.areaAfetada=sqlite3_column_double(stmt,5);o.data=reinterpret_cast<const char*>(sqlite3_column_text(stmt,6));o.incidenciaPercentual=sqlite3_column_double(stmt,7);ocorrencias.push_back(o);}sqlite3_finalize(stmt);return {true,"Ocorrencias consultadas com sucesso."};
}
