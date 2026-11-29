//Modulo responsavel por disponibilizar os servicos do Talhion atraves de uma API REST

#include <httplib.h>
#include <nlohmann/json.hpp>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "api_server.h"
#include "auth_service.h"
#include "configuracoes_service.h"
#include "dashboard_service.h"
#include "database_migrations.h"
#include "notificacoes_service.h"
#include "meteorologia_service.h"
#include "producoes_service.h"
#include "talhoes_service.h"
#include "pragas_service.h"
#include "clima_service.h"
#include "risco_service.h"
#include "historico_service.h"
#include "relatorios_service.h"
#include "modelos.h"
#include "resultado.h"
#include "agro_api.h"

using json = nlohmann::json;

namespace {

void responderJson(httplib::Response &res, const json &conteudo, int status = 200)
{
    res.status = status;
    res.set_content(conteudo.dump(4), "application/json; charset=utf-8");
}

json erroJson(const std::string &codigo, const std::string &mensagem)
{
    return {{"sucesso", false}, {"codigo", codigo}, {"mensagem", mensagem}};
}

json resultadoParaJson(const ResultadoOperacao &r)
{
    return {{"sucesso", r.sucesso}, {"mensagem", r.mensagem}};
}

std::string tokenDaRequisicao(const httplib::Request &req)
{
    if (!req.has_header("Authorization")) return {};
    std::string valor = req.get_header_value("Authorization");
    const std::string prefixo = "Bearer ";
    return valor.rfind(prefixo, 0) == 0 ? valor.substr(prefixo.size()) : std::string{};
}

thread_local int auditorId=0;
thread_local std::string auditorNome;

bool autorizar(const httplib::Request &req, httplib::Response &res, sqlite3 *db, UsuarioDTO *usuario = nullptr, bool somenteAdmin = false)
{
    const std::string token = tokenDaRequisicao(req);
    if (token.empty()) {
        responderJson(res, erroJson("NAO_AUTENTICADO", "Autenticacao obrigatoria."), 401);
        return false;
    }

    UsuarioDTO atual;
    ResultadoOperacao r = servicoUsuarioDaSessao(db, token, atual);
    if (!r.sucesso) {
        responderJson(res, erroJson("SESSAO_INVALIDA", r.mensagem), 401);
        return false;
    }

    if (somenteAdmin && atual.perfil != "ADMIN") {
        responderJson(res, erroJson("ACESSO_NEGADO", "Esta operacao exige perfil ADMIN."), 403);
        return false;
    }

    const bool escrita=req.method=="POST"||req.method=="PUT"||req.method=="DELETE";
    if(escrita && atual.perfil=="OPERADOR" && req.path.rfind("/api/ocorrencias",0)!=0 && req.path.rfind("/api/alertas",0)!=0 && req.path.rfind("/api/auth/",0)!=0 && req.path.rfind("/api/agro/",0)!=0){responderJson(res,erroJson("ACESSO_NEGADO","Operador restrito aos registros de campo."),403);return false;}
    if(escrita && atual.perfil=="AGRONOMO" && req.path.rfind("/api/configuracoes",0)==0){responderJson(res,erroJson("ACESSO_NEGADO","Configuracoes restritas ao administrador ou produtor."),403);return false;}
    auditorId=atual.id; auditorNome=atual.usuario;
    if (usuario) *usuario = atual;
    return true;
}

json usuarioJson(const UsuarioDTO &u)
{
    return {{"id",u.id},{"nome",u.nome},{"usuario",u.usuario},{"perfil",u.perfil},{"ativo",u.ativo},{"deveTrocarSenha",u.deveTrocarSenha},{"criadoEm",u.criadoEm}};
}

json talhaoJson(const TalhaoDTO &t)
{
    std::string nomeLocal;
    if (t.latitude && t.longitude) {
        LocalizacaoDTO local;
        if (servicoObterLocalizacaoCoordenadas(*t.latitude, *t.longitude, local).sucesso) {
            nomeLocal = local.cidade;
            if (!local.estado.empty()) nomeLocal += " - " + local.estado;
        }
    }
    return {{"codigo",t.codigo},{"nome",t.nome},{"area",t.area},{"plantacao",t.plantacao},{"localizacao",nomeLocal},{"latitude",t.latitude ? json(*t.latitude) : json(nullptr)},{"longitude",t.longitude ? json(*t.longitude) : json(nullptr)}};
}

json pragaJson(const PragaDTO &p)
{
    return {{"codigo",p.codigo},{"nome",p.nome},{"descricao",p.descricao},{"nivelRisco",p.nivelRisco},{"imagem",p.imagem},{"imagemCredito",p.imagemCredito}};
}

json producaoJson(const ProducaoDTO &p)
{
    return {{"id",p.id},{"codigoTalhao",p.codigoTalhao},{"nomeTalhao",p.nomeTalhao},{"cultura",p.cultura},{"area",p.area},{"dataPlantio",p.dataPlantio},{"dataColheitaPrevista",p.dataColheitaPrevista},{"dataColheitaReal",p.dataColheitaReal},{"status",p.status},{"observacao",p.observacao},{"criadoEm",p.criadoEm}};
}

json ocorrenciaJson(const OcorrenciaPragaDTO &o)
{
    return {{"codigo",o.codigo},{"codigoPraga",o.codigoPraga},{"codigoTalhao",o.codigoTalhao},{"idProducao",o.idProducao},{"nivelInfestacao",o.nivelInfestacao},{"areaAfetada",o.areaAfetada},{"incidenciaPercentual",o.incidenciaPercentual},{"data",o.data}};
}

json climaJson(const RegistroClimaDTO &r)
{
    return {{"id",r.id},{"codigoTalhao",r.codigoTalhao},{"temperatura",r.temperatura},{"umidade",r.umidade},{"data",r.data},{"hora",r.hora}};
}

json riscoJson(const RiscoTalhaoDTO &r)
{
    const double percentual = r.percentual;
    const double pragas = (r.riscoPraga / 4.0) * 100.0;
    const double clima = ((r.riscoTemperatura + r.riscoUmidade) / 8.0) * 100.0;

    json previsao = json::array();
    for (const auto &dia : r.previsao5Dias) {
        previsao.push_back({
            {"data", dia.data},
            {"riscoTemperatura", dia.riscoTemperatura},
            {"riscoUmidade", dia.riscoUmidade},
            {"riscoPraga", dia.riscoPraga},
            {"riscoFinal", dia.riscoFinal},
            {"percentual", dia.percentual},
            {"classificacao", dia.classificacao},
            {"temperaturaMaxima", dia.temperaturaMaxima},
            {"temperaturaMinima", dia.temperaturaMinima},
            {"umidadeMaxima", dia.umidadeMaxima},
            {"umidadeMinima", dia.umidadeMinima},
            {"probabilidadePrecipitacao", dia.probabilidadePrecipitacao}
        });
    }

    return {
        {"codigoTalhao",r.codigoTalhao},
        {"nomeTalhao",r.nomeTalhao},{"disponivel",r.disponivel},{"motivo",r.motivo},
        {"riscoTemperatura",r.riscoTemperatura},
        {"riscoUmidade",r.riscoUmidade},
        {"riscoPraga",r.riscoPraga},
        {"riscoFinal",r.riscoFinal},
        {"percentual",percentual},
        {"classificacao",r.classificacao},
        {"composicao",{{"pragas",pragas},{"clima",clima}}},
        {"previsao5Dias",previsao}
    };
}

json notificacaoJson(const NotificacaoDTO &a)
{
    return {{"id",a.id},{"tipo",a.tipo},{"severidade",a.severidade},{"titulo",a.titulo},{"mensagem",a.mensagem},{"codigoTalhao",a.codigoTalhao},{"idProducao",a.idProducao},{"lido",a.lido},{"criadoEm",a.criadoEm},{"estado",a.estado}};
}

json configuracaoJson(const ConfiguracaoDTO &c)
{
    return {{"nomePropriedade",c.nomePropriedade},{"unidadeArea",c.unidadeArea},{"idioma",c.idioma},{"alertasPragas",c.alertaPragas},{"alertasClima",c.alertaClima},{"alertasRisco",c.alertaRisco},{"relatoriosAutomaticos",c.relatoriosAutomaticos},{"latitude",c.latitude},{"longitude",c.longitude},{"pesoPragas",c.pesoPragas},{"pesoClima",c.pesoClima},{"pesoHistorico",c.pesoHistorico},{"localizacaoConfigurada",c.localizacaoConfigurada}};
}

TalhaoDTO jsonParaTalhao(const json &j)
{
    TalhaoDTO t; t.codigo=j.value("codigo",0); t.nome=j.value("nome",""); t.area=j.value("area",0.0); t.plantacao=j.value("plantacao",""); if(j.contains("latitude") && j["latitude"].is_number()) t.latitude=j["latitude"].get<double>(); if(j.contains("longitude") && j["longitude"].is_number()) t.longitude=j["longitude"].get<double>(); return t;
}

PragaDTO jsonParaPraga(const json &j)
{
    PragaDTO p; p.codigo=j.value("codigo",0); p.nome=j.value("nome",""); p.descricao=j.value("descricao",""); p.nivelRisco=j.value("nivelRisco",0); p.imagem=j.value("imagem",""); p.imagemCredito=j.value("imagemCredito",""); return p;
}

ProducaoDTO jsonParaProducao(const json &j)
{
    ProducaoDTO p; p.id=j.value("id",0); p.codigoTalhao=j.value("codigoTalhao",0); p.cultura=j.value("cultura",""); p.area=j.value("area",0.0); p.dataPlantio=j.value("dataPlantio",""); p.dataColheitaPrevista=j.value("dataColheitaPrevista",""); p.dataColheitaReal=j.value("dataColheitaReal",""); p.status=j.value("status","PLANEJADA"); p.observacao=j.value("observacao",""); return p;
}

OcorrenciaPragaDTO jsonParaOcorrencia(const json &j)
{
    OcorrenciaPragaDTO o; o.codigo=j.value("codigo",0); o.codigoPraga=j.value("codigoPraga",0); o.codigoTalhao=j.value("codigoTalhao",0); o.idProducao=j.value("idProducao",0); o.nivelInfestacao=j.value("nivelInfestacao",0); o.areaAfetada=j.value("areaAfetada",0.0); o.data=j.value("data",""); return o;
}

RegistroClimaDTO jsonParaClima(const json &j)
{
    RegistroClimaDTO r; r.id=j.value("id",0); r.codigoTalhao=j.value("codigoTalhao",0); r.temperatura=j.value("temperatura",0.0); r.umidade=j.value("umidade",0.0); r.data=j.value("data",""); r.hora=j.value("hora",""); return r;
}

ConfiguracaoDTO jsonParaConfiguracao(const json &j)
{
    ConfiguracaoDTO c; c.nomePropriedade=j.value("nomePropriedade","Fazenda Talhion"); c.unidadeArea=j.value("unidadeArea","Hectares (ha)"); c.idioma=j.value("idioma","Português (Brasil)"); c.alertaPragas=j.value("alertasPragas",true); c.alertaClima=j.value("alertasClima",true); c.alertaRisco=j.value("alertasRisco",true); c.relatoriosAutomaticos=j.value("relatoriosAutomaticos",false); c.latitude=j.value("latitude",0.0); c.longitude=j.value("longitude",0.0); c.pesoPragas=j.value("pesoPragas",0.50); c.pesoClima=j.value("pesoClima",0.30); c.pesoHistorico=j.value("pesoHistorico",0.20); c.localizacaoConfigurada=j.value("localizacaoConfigurada",true); return c;
}

json previsaoJson(const PrevisaoMeteorologicaDTO &p)
{
    json dias=json::array();
    for(const auto &d:p.dias){
        dias.push_back({
            {"data",d.data},{"codigoClima",d.codigoClima},{"temperaturaMaxima",d.temperaturaMaxima},
            {"temperaturaMinima",d.temperaturaMinima},{"umidadeMaxima",d.umidadeMaxima},{"umidadeMinima",d.umidadeMinima},
            {"probabilidadePrecipitacao",d.probabilidadePrecipitacao},{"precipitacao",d.precipitacao},{"ventoMaximo",d.ventoMaximo}
        });
    }
    return {
        {"latitude",p.latitude},{"longitude",p.longitude},{"timezone",p.timezone},{"atualizadoEm",p.atualizadoEm},
        {"atual",{{"temperatura",p.temperaturaAtual},{"umidade",p.umidadeAtual},{"precipitacao",p.precipitacaoAtual},{"vento",p.ventoAtual},{"codigoClima",p.codigoClimaAtual}}},
        {"dias",dias}
    };
}

void jsonInvalido(httplib::Response &res)
{
    responderJson(res, erroJson("JSON_INVALIDO", "JSON invalido ou campos com tipos incorretos."), 400);
}

std::string lerArquivo(const std::string &caminho)
{
    std::ifstream arquivo(caminho, std::ios::binary);
    if (!arquivo) return {};
    std::ostringstream conteudo; conteudo << arquivo.rdbuf(); return conteudo.str();
}

}

void iniciarServidorApi(sqlite3 *db, const std::string &host, int porta)
{
    httplib::Server servidor;

    servidor.set_default_headers({
        {"Access-Control-Allow-Origin","*"},
        {"Access-Control-Allow-Headers","Content-Type, Authorization"},
        {"Access-Control-Allow-Methods","GET, POST, PUT, DELETE, OPTIONS"}
    });

    servidor.Options(R"(/api/.*)",[](const httplib::Request &,httplib::Response &res){res.status=204;});

    // Auditoria de operacoes autenticadas bem-sucedidas, sem corpos ou credenciais.
    servidor.set_logger([db](const httplib::Request &req,const httplib::Response &res){
        if(auditorId>0 && res.status>=200 && res.status<300 && (req.method=="POST"||req.method=="PUT"||req.method=="DELETE")){
            try{auto st=agro::preparar(db,"INSERT INTO auditoria_api(usuario_id,usuario,metodo,rota) VALUES(?,?,?,?)");agro::bind(st.get(),1,auditorId);agro::bind(st.get(),2,auditorNome);agro::bind(st.get(),3,req.method);agro::bind(st.get(),4,req.path);sqlite3_step(st.get());}catch(...){}
        } auditorId=0;auditorNome.clear();
    });
    servidor.Get("/api/agro-referencias",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;try{responderJson(res,{{"sucesso",true},{"dados",agro::referencias(db)}});}catch(const std::exception&e){responderJson(res,erroJson("AGRO_ERRO",e.what()),500);}});
    servidor.Get("/api/agro-indicadores",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;try{responderJson(res,{{"sucesso",true},{"dados",agro::indicadores(db)}});}catch(const std::exception&e){responderJson(res,erroJson("AGRO_ERRO",e.what()),500);}});
    servidor.Get("/api/agro-risco-detalhado",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;try{responderJson(res,{{"sucesso",true},{"dados",agro::riscosDetalhados(db)}});}catch(const std::exception&e){responderJson(res,erroJson("AGRO_ERRO",e.what()),500);}});
    auto agroHandler=[db](const httplib::Request &req,httplib::Response &res){
        UsuarioDTO u;if(!autorizar(req,res,db,&u))return;
        try{std::string nome=req.matches[1];auto m=agro::modulo(nome);bool escrita=req.method!="GET";
            if((m.value("admin",false)&&u.perfil!="ADMIN")||(escrita&&u.perfil=="OPERADOR"&&nome!="monitoramentos"&&nome!="caderno_campo"&&nome!="irrigacoes"&&nome!="tratamentos"&&nome!="sensores"&&nome!="evidencias_ocorrencia")){responderJson(res,erroJson("ACESSO_NEGADO","Perfil sem permissao neste modulo."),403);return;}
            if(req.method=="GET"){responderJson(res,{{"sucesso",true},{"dados",agro::listar(db,m)}});return;}
            int id=req.matches.size()>2?std::stoi(req.matches[2]):0;
            if(req.method=="DELETE")agro::excluir(db,m,id);else agro::salvar(db,m,json::parse(req.body),id);
            responderJson(res,{{"sucesso",true},{"mensagem","Operacao concluida."}},req.method=="POST"?201:200);
        }catch(const std::exception&e){responderJson(res,erroJson("AGRO_INVALIDO",e.what()),400);}
    };
    servidor.Get(R"(/api/agro/([a-z_]+))",agroHandler);
    servidor.Post(R"(/api/agro/([a-z_]+))",agroHandler);
    servidor.Put(R"(/api/agro/([a-z_]+)/(\d+))",agroHandler);
    servidor.Delete(R"(/api/agro/([a-z_]+)/(\d+))",agroHandler);

    //Rotas publicas
    servidor.Get("/api/health",[db](const httplib::Request &,httplib::Response &res){responderJson(res,{{"sucesso",true},{"sistema","Talhion"},{"versao","0.7.1"},{"api","online"},{"banco","online"},{"schema",obterVersaoSchema(db)}});});
    servidor.Get("/api/auth/status",[db](const httplib::Request &,httplib::Response &res){responderJson(res,{{"sucesso",true},{"dados",{{"configurado",servicoPossuiUsuarios(db)}}}});});

    servidor.Post("/api/auth/configurar-primeiro-usuario",[db](const httplib::Request &req,httplib::Response &res){try{json j=json::parse(req.body);UsuarioDTO u;auto r=servicoConfigurarPrimeiroUsuario(db,j.value("nome",""),j.value("usuario",""),j.value("senha",""),u);responderJson(res,r.sucesso?json{{"sucesso",true},{"mensagem",r.mensagem},{"dados",usuarioJson(u)}}:erroJson("CONFIGURACAO_INICIAL_INVALIDA",r.mensagem),r.sucesso?201:400);}catch(...){jsonInvalido(res);}});

    servidor.Post("/api/auth/login",[db](const httplib::Request &req,httplib::Response &res){try{json j=json::parse(req.body);std::string token;UsuarioDTO u;auto r=servicoLogin(db,j.value("usuario",""),j.value("senha",""),token,u);if(!r.sucesso){responderJson(res,erroJson("LOGIN_INVALIDO",r.mensagem),401);return;}responderJson(res,{{"sucesso",true},{"mensagem",r.mensagem},{"dados",{{"token",token},{"usuario",usuarioJson(u)}}}});}catch(...){jsonInvalido(res);}});

    servidor.Post("/api/auth/logout",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;responderJson(res,resultadoParaJson(servicoLogout(db,tokenDaRequisicao(req))));});
    servidor.Get("/api/auth/me",[db](const httplib::Request &req,httplib::Response &res){UsuarioDTO u;if(!autorizar(req,res,db,&u))return;responderJson(res,{{"sucesso",true},{"dados",usuarioJson(u)}});});

    //Usuarios
    servidor.Get("/api/usuarios",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db,nullptr,true))return;std::vector<UsuarioDTO> itens;auto r=servicoListarUsuarios(db,itens);json dados=json::array();for(const auto &u:itens)dados.push_back(usuarioJson(u));responderJson(res,{{"sucesso",r.sucesso},{"mensagem",r.mensagem},{"dados",dados}},r.sucesso?200:500);});
    servidor.Post("/api/usuarios",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db,nullptr,true))return;try{json j=json::parse(req.body);UsuarioDTO u;auto r=servicoCriarUsuario(db,j.value("nome",""),j.value("usuario",""),j.value("senha",""),j.value("perfil","PRODUTOR"),u);responderJson(res,r.sucesso?json{{"sucesso",true},{"mensagem",r.mensagem},{"dados",usuarioJson(u)}}:erroJson("USUARIO_INVALIDO",r.mensagem),r.sucesso?201:400);}catch(...){jsonInvalido(res);}});
    servidor.Put(R"(/api/usuarios/(\d+))",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db,nullptr,true))return;try{json j=json::parse(req.body);UsuarioDTO u;u.id=std::stoi(req.matches[1]);u.nome=j.value("nome","");u.usuario=j.value("usuario","");u.perfil=j.value("perfil","PRODUTOR");u.ativo=j.value("ativo",true);auto r=servicoEditarUsuario(db,u);responderJson(res,r.sucesso?resultadoParaJson(r):erroJson("USUARIO_INVALIDO",r.mensagem),r.sucesso?200:400);}catch(...){jsonInvalido(res);}});
    servidor.Put(R"(/api/usuarios/(\d+)/senha)",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db,nullptr,true))return;try{json j=json::parse(req.body);auto r=servicoAlterarSenha(db,std::stoi(req.matches[1]),j.value("senha",""));responderJson(res,r.sucesso?resultadoParaJson(r):erroJson("SENHA_INVALIDA",r.mensagem),r.sucesso?200:400);}catch(...){jsonInvalido(res);}});
    servidor.Delete(R"(/api/usuarios/(\d+))",[db](const httplib::Request &req,httplib::Response &res){UsuarioDTO atual;if(!autorizar(req,res,db,&atual,true))return;auto r=servicoExcluirUsuario(db,std::stoi(req.matches[1]),atual.id);responderJson(res,r.sucesso?resultadoParaJson(r):erroJson("USUARIO_NAO_EXCLUIDO",r.mensagem),r.sucesso?200:400);});

    //Configuracoes
    servidor.Get("/api/configuracoes",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;ConfiguracaoDTO c;auto r=servicoObterConfiguracoes(db,c);responderJson(res,r.sucesso?json{{"sucesso",true},{"dados",configuracaoJson(c)}}:erroJson("CONFIGURACAO_ERRO",r.mensagem),r.sucesso?200:500);});
    servidor.Put("/api/configuracoes",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db,nullptr,true))return;try{auto r=servicoSalvarConfiguracoes(db,jsonParaConfiguracao(json::parse(req.body)));responderJson(res,r.sucesso?resultadoParaJson(r):erroJson("CONFIGURACAO_INVALIDA",r.mensagem),r.sucesso?200:400);}catch(...){jsonInvalido(res);}});

    //Localizacao legivel correspondente as coordenadas configuradas
    servidor.Get("/api/localizacao",[db](const httplib::Request &req,httplib::Response &res){
        if(!autorizar(req,res,db))return;
        LocalizacaoDTO localizacao;
        ResultadoOperacao r;
        if (req.has_param("talhao")) {
            try {
                TalhaoDTO t;
                r = servicoBuscarTalhao(db, std::stoi(req.get_param_value("talhao")), t);
                if (r.sucesso) {
                    if (t.latitude && t.longitude) r = servicoObterLocalizacaoCoordenadas(*t.latitude, *t.longitude, localizacao);
                    else r = {false, "Talhao sem coordenadas."};
                }
            } catch (...) { jsonInvalido(res); return; }
        } else r=servicoObterLocalizacaoConfigurada(db,localizacao);
        responderJson(
            res,
            r.sucesso
                ? json{{"sucesso",true},{"dados",{{"latitude",localizacao.latitude},{"longitude",localizacao.longitude},{"cidade",localizacao.cidade},{"estado",localizacao.estado},{"pais",localizacao.pais},{"nomeCompleto",localizacao.nomeCompleto}}}}
                : erroJson("LOCALIZACAO_INDISPONIVEL",r.mensagem),
            r.sucesso?200:503
        );
    });

    //Talhoes
    servidor.Get("/api/talhoes",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;std::vector<TalhaoDTO> itens;auto r=servicoListarTalhoes(db,itens);json dados=json::array();for(const auto &x:itens)dados.push_back(talhaoJson(x));responderJson(res,{{"sucesso",r.sucesso},{"mensagem",r.mensagem},{"dados",dados}},r.sucesso?200:500);});
    servidor.Get(R"(/api/talhoes/(\d+))",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;TalhaoDTO t;auto r=servicoBuscarTalhao(db,std::stoi(req.matches[1]),t);responderJson(res,r.sucesso?json{{"sucesso",true},{"dados",talhaoJson(t)}}:erroJson("TALHAO_NAO_ENCONTRADO",r.mensagem),r.sucesso?200:404);});
    servidor.Post("/api/talhoes",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;try{auto r=servicoCadastrarTalhao(db,jsonParaTalhao(json::parse(req.body)));responderJson(res,r.sucesso?resultadoParaJson(r):erroJson("TALHAO_INVALIDO",r.mensagem),r.sucesso?201:400);}catch(...){jsonInvalido(res);}});
    servidor.Put(R"(/api/talhoes/(\d+))",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;try{TalhaoDTO t=jsonParaTalhao(json::parse(req.body));t.codigo=std::stoi(req.matches[1]);auto r=servicoEditarTalhao(db,t);responderJson(res,r.sucesso?resultadoParaJson(r):erroJson("TALHAO_INVALIDO",r.mensagem),r.sucesso?200:400);}catch(...){jsonInvalido(res);}});
    servidor.Delete(R"(/api/talhoes/(\d+))",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;auto r=servicoExcluirTalhao(db,std::stoi(req.matches[1]));responderJson(res,r.sucesso?resultadoParaJson(r):erroJson("TALHAO_NAO_EXCLUIDO",r.mensagem),r.sucesso?200:409);});

    //Producoes
    servidor.Get("/api/producoes",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;std::vector<ProducaoDTO> itens;auto r=servicoListarProducoes(db,itens);json dados=json::array();for(const auto &x:itens)dados.push_back(producaoJson(x));responderJson(res,{{"sucesso",r.sucesso},{"dados",dados},{"mensagem",r.mensagem}},r.sucesso?200:500);});
    servidor.Get(R"(/api/producoes/(\d+))",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;ProducaoDTO p;auto r=servicoBuscarProducao(db,std::stoi(req.matches[1]),p);responderJson(res,r.sucesso?json{{"sucesso",true},{"dados",producaoJson(p)}}:erroJson("PRODUCAO_NAO_ENCONTRADA",r.mensagem),r.sucesso?200:404);});
    servidor.Get(R"(/api/producoes/talhao/(\d+))",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;std::vector<ProducaoDTO> itens;auto r=servicoListarProducoesPorTalhao(db,std::stoi(req.matches[1]),itens);json dados=json::array();for(const auto &x:itens)dados.push_back(producaoJson(x));responderJson(res,{{"sucesso",r.sucesso},{"dados",dados}},r.sucesso?200:500);});
    servidor.Post("/api/producoes",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;try{auto p=jsonParaProducao(json::parse(req.body));auto c=agro::preparar(db,"SELECT nome FROM culturas WHERE nome=? COLLATE NOCASE");agro::bind(c.get(),1,p.cultura);if(sqlite3_step(c.get())!=SQLITE_ROW){responderJson(res,erroJson("CULTURA_INVALIDA","Cadastre a cultura em Gestao agricola."),400);return;}p.cultura=reinterpret_cast<const char*>(sqlite3_column_text(c.get(),0));c.reset();auto r=servicoCadastrarProducao(db,p);responderJson(res,r.sucesso?resultadoParaJson(r):erroJson("PRODUCAO_INVALIDA",r.mensagem),r.sucesso?201:400);}catch(...){jsonInvalido(res);}});
    servidor.Put(R"(/api/producoes/(\d+))",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;try{ProducaoDTO p=jsonParaProducao(json::parse(req.body));p.id=std::stoi(req.matches[1]);auto c=agro::preparar(db,"SELECT nome FROM culturas WHERE nome=? COLLATE NOCASE");agro::bind(c.get(),1,p.cultura);if(sqlite3_step(c.get())!=SQLITE_ROW){responderJson(res,erroJson("CULTURA_INVALIDA","Cadastre a cultura em Gestao agricola."),400);return;}p.cultura=reinterpret_cast<const char*>(sqlite3_column_text(c.get(),0));c.reset();auto r=servicoEditarProducao(db,p);responderJson(res,r.sucesso?resultadoParaJson(r):erroJson("PRODUCAO_INVALIDA",r.mensagem),r.sucesso?200:400);}catch(...){jsonInvalido(res);}});
    servidor.Delete(R"(/api/producoes/(\d+))",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;auto r=servicoExcluirProducao(db,std::stoi(req.matches[1]));responderJson(res,r.sucesso?resultadoParaJson(r):erroJson("PRODUCAO_NAO_EXCLUIDA",r.mensagem),r.sucesso?200:409);});

    //Pragas e ocorrencias
    servidor.Get("/api/pragas",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;std::vector<PragaDTO> itens;auto r=servicoListarPragas(db,itens);json dados=json::array();for(const auto &x:itens)dados.push_back(pragaJson(x));responderJson(res,{{"sucesso",r.sucesso},{"dados",dados}},r.sucesso?200:500);});
    servidor.Post("/api/pragas",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;try{auto r=servicoCadastrarPraga(db,jsonParaPraga(json::parse(req.body)));responderJson(res,r.sucesso?resultadoParaJson(r):erroJson("PRAGA_INVALIDA",r.mensagem),r.sucesso?201:400);}catch(...){jsonInvalido(res);}});
    servidor.Put(R"(/api/pragas/(\d+))",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;try{PragaDTO p=jsonParaPraga(json::parse(req.body));p.codigo=std::stoi(req.matches[1]);auto r=servicoEditarPraga(db,p);responderJson(res,r.sucesso?resultadoParaJson(r):erroJson("PRAGA_INVALIDA",r.mensagem),r.sucesso?200:400);}catch(...){jsonInvalido(res);}});
    servidor.Delete(R"(/api/pragas/(\d+))",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;auto r=servicoExcluirPraga(db,std::stoi(req.matches[1]));responderJson(res,r.sucesso?resultadoParaJson(r):erroJson("PRAGA_NAO_EXCLUIDA",r.mensagem),r.sucesso?200:409);});

    servidor.Get("/api/ocorrencias",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;std::vector<OcorrenciaPragaDTO> itens;auto r=servicoListarOcorrencias(db,itens);json dados=json::array();for(const auto &x:itens)dados.push_back(ocorrenciaJson(x));responderJson(res,{{"sucesso",r.sucesso},{"dados",dados}},r.sucesso?200:500);});
    servidor.Post("/api/ocorrencias",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;try{auto r=servicoCadastrarOcorrencia(db,jsonParaOcorrencia(json::parse(req.body)));responderJson(res,r.sucesso?resultadoParaJson(r):erroJson("OCORRENCIA_INVALIDA",r.mensagem),r.sucesso?201:400);}catch(...){jsonInvalido(res);}});
    servidor.Put(R"(/api/ocorrencias/(\d+))",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;try{auto o=jsonParaOcorrencia(json::parse(req.body));o.codigo=std::stoi(req.matches[1]);auto r=servicoEditarOcorrencia(db,o);responderJson(res,r.sucesso?resultadoParaJson(r):erroJson("OCORRENCIA_INVALIDA",r.mensagem),r.sucesso?200:400);}catch(...){jsonInvalido(res);}});
    servidor.Delete(R"(/api/ocorrencias/(\d+))",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;auto r=servicoExcluirOcorrencia(db,std::stoi(req.matches[1]));responderJson(res,r.sucesso?resultadoParaJson(r):erroJson("OCORRENCIA_NAO_EXCLUIDA",r.mensagem),r.sucesso?200:400);});

    servidor.Get(R"(/api/clima/talhoes/(\d+))",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;try{PrevisaoMeteorologicaDTO p;auto r=servicoObterPrevisaoTalhao(db,std::stoi(req.matches[1]),p);responderJson(res,r.sucesso?json{{"sucesso",true},{"dados",previsaoJson(p)}}:erroJson("PREVISAO_INDISPONIVEL",r.mensagem),r.sucesso?200:503);}catch(...){jsonInvalido(res);}});
    //Clima - a partir da v0.7 nao existe cadastro manual; os dados sao obtidos da previsao meteorologica
    servidor.Get("/api/clima",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;PrevisaoMeteorologicaDTO p;auto r=servicoObterPrevisaoMeteorologica(db,p);responderJson(res,r.sucesso?json{{"sucesso",true},{"dados",previsaoJson(p)}}:erroJson("PREVISAO_INDISPONIVEL",r.mensagem),r.sucesso?200:503);});
    servidor.Get("/api/clima/previsao",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;PrevisaoMeteorologicaDTO p;auto r=servicoObterPrevisaoMeteorologica(db,p);responderJson(res,r.sucesso?json{{"sucesso",true},{"dados",previsaoJson(p)}}:erroJson("PREVISAO_INDISPONIVEL",r.mensagem),r.sucesso?200:503);});

    //Riscos
    servidor.Get("/api/riscos",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;std::vector<RiscoTalhaoDTO> itens;auto r=servicoListarRiscos(db,itens);json dados=json::array();for(const auto &x:itens)dados.push_back(riscoJson(x));responderJson(res,{{"sucesso",r.sucesso},{"dados",dados}},r.sucesso?200:500);});
    servidor.Get(R"(/api/riscos/(\d+))",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;RiscoTalhaoDTO x;auto r=servicoCalcularRiscoTalhao(db,std::stoi(req.matches[1]),x);responderJson(res,r.sucesso?json{{"sucesso",true},{"dados",riscoJson(x)}}:erroJson("RISCO_NAO_ENCONTRADO",r.mensagem),r.sucesso?200:404);});

    //Alertas persistentes
    servidor.Get("/api/alertas",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;std::vector<NotificacaoDTO> itens;auto r=servicoListarNotificacoes(db,itens,false);json dados=json::array();for(const auto &x:itens)dados.push_back(notificacaoJson(x));responderJson(res,{{"sucesso",r.sucesso},{"dados",dados}},r.sucesso?200:500);});
    servidor.Get("/api/alertas/nao-lidos",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;std::vector<NotificacaoDTO> itens;auto r=servicoListarNotificacoes(db,itens,true);json dados=json::array();for(const auto &x:itens)dados.push_back(notificacaoJson(x));responderJson(res,{{"sucesso",r.sucesso},{"dados",dados}},r.sucesso?200:500);});
    servidor.Put(R"(/api/alertas/(\d+)/lido)",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;auto r=servicoMarcarNotificacaoLida(db,std::stoi(req.matches[1]));responderJson(res,resultadoParaJson(r),r.sucesso?200:400);});
    servidor.Put("/api/alertas/marcar-todos-lidos",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;auto r=servicoMarcarTodasNotificacoesLidas(db);responderJson(res,resultadoParaJson(r),r.sucesso?200:500);});

    servidor.Put(R"(/api/alertas/(\d+)/estado)",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;try{auto estado=json::parse(req.body).value("estado","");auto r=servicoAlterarEstadoNotificacao(db,std::stoi(req.matches[1]),estado);responderJson(res,r.sucesso?resultadoParaJson(r):erroJson("ESTADO_INVALIDO",r.mensagem),r.sucesso?200:400);}catch(...){jsonInvalido(res);}});
    //Dashboard
    servidor.Get("/api/dashboard/resumo",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;DashboardResumoDTO d;auto r=servicoDashboardResumo(db,d);responderJson(res,r.sucesso?json{{"sucesso",true},{"dados",{{"producoesAtivas",d.producoesAtivas},{"alertasPragas",d.alertasPragas},{"alertasClima",d.alertasClima},{"alertasRisco",d.alertasRisco},{"alertasNaoLidos",d.alertasNaoLidos},{"possuiClima",d.possuiClima},{"temperaturaAtual",d.temperaturaAtual},{"umidadeAtual",d.umidadeAtual},{"riscoPercentual",d.riscoPercentual},{"riscoClassificacao",d.riscoClassificacao},{"talhoesTotal",d.talhoesTotal},{"talhoesRiscoAlto",d.talhoesRiscoAlto},{"talhoesSemRisco",d.talhoesSemRisco},{"areaTotal",d.areaTotal},{"areaCultivada",d.areaCultivada}}}}:erroJson("DASHBOARD_ERRO",r.mensagem),r.sucesso?200:500);});
    servidor.Get("/api/dashboard/risco-evolucao",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;std::vector<PontoRiscoDTO> itens;auto r=servicoDashboardEvolucaoRisco(db,itens);json dados=json::array();for(const auto &p:itens)dados.push_back({{"data",p.data},{"percentual",p.percentual}});responderJson(res,{{"sucesso",r.sucesso},{"dados",dados}},r.sucesso?200:500);});
    servidor.Get("/api/dashboard/alertas-recentes",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;std::vector<NotificacaoDTO> itens;auto r=servicoListarNotificacoes(db,itens,false);json dados=json::array();for(std::size_t i=0;i<itens.size()&&i<5;++i)dados.push_back(notificacaoJson(itens[i]));responderJson(res,{{"sucesso",r.sucesso},{"dados",dados}},r.sucesso?200:500);});

    //Historico existente
    servidor.Get("/api/historico",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;std::vector<HistoricoOcorrenciaDTO> itens;auto r=servicoListarHistorico(db,itens);json dados=json::array();for(const auto &x:itens)dados.push_back({{"codigoOcorrencia",x.codigoOcorrencia},{"codigoTalhao",x.codigoTalhao},{"nomeTalhao",x.nomeTalhao},{"nomePraga",x.nomePraga},{"nivelInfestacao",x.nivelInfestacao},{"areaAfetada",x.areaAfetada},{"data",x.data}});responderJson(res,{{"sucesso",r.sucesso},{"dados",dados}},r.sucesso?200:500);});

    //Relatorios
    servidor.Get("/api/relatorios/producao",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;std::vector<ProducaoDTO> itens;auto r=servicoListarProducoes(db,itens);json dados=json::array();for(const auto &x:itens)dados.push_back(producaoJson(x));responderJson(res,{{"sucesso",r.sucesso},{"dados",dados}},r.sucesso?200:500);});
    servidor.Get("/api/relatorios/clima",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;std::vector<RelatorioClimaDTO> itens;auto r=servicoRelatorioClima(db,itens);json dados=json::array();for(const auto &x:itens)dados.push_back({{"codigoTalhao",x.codigoTalhao},{"nomeTalhao",x.nomeTalhao},{"data",x.data},{"hora",x.hora},{"temperatura",x.temperatura},{"umidade",x.umidade}});responderJson(res,{{"sucesso",r.sucesso},{"dados",dados}},r.sucesso?200:500);});
    servidor.Get("/api/relatorios/pragas-clima",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;std::vector<RelatorioPragaClimaDTO> itens;auto r=servicoRelatorioPragasClima(db,itens);json dados=json::array();for(const auto &x:itens)dados.push_back({{"codigoTalhao",x.codigoTalhao},{"nomeTalhao",x.nomeTalhao},{"codigoPraga",x.codigoPraga},{"nomePraga",x.nomePraga},{"nivelInfestacao",x.nivelInfestacao},{"areaAfetada",x.areaAfetada},{"dataOcorrencia",x.dataOcorrencia},{"possuiClima",x.possuiClima},{"temperatura",x.temperatura},{"umidade",x.umidade},{"dataClima",x.dataClima}});responderJson(res,{{"sucesso",r.sucesso},{"dados",dados}},r.sucesso?200:500);});
    servidor.Get("/api/relatorios/resumo",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;if(!req.has_param("inicio")||!req.has_param("fim")){responderJson(res,erroJson("PERIODO_OBRIGATORIO","Informe os parametros inicio e fim."),400);return;}ResumoPeriodoDTO x;auto r=servicoResumoPeriodo(db,req.get_param_value("inicio"),req.get_param_value("fim"),x);responderJson(res,r.sucesso?json{{"sucesso",true},{"dados",{{"dataInicial",x.dataInicial},{"dataFinal",x.dataFinal},{"quantidadeRegistros",x.quantidadeRegistros},{"temperaturaMedia",x.temperaturaMedia},{"umidadeMedia",x.umidadeMedia},{"maiorTemperatura",x.maiorTemperatura},{"menorTemperatura",x.menorTemperatura}}}}:erroJson("RELATORIO_ERRO",r.mensagem),r.sucesso?200:400);});

    servidor.Get("/api/relatorios/download/csv",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;std::vector<ProducaoDTO> itens;auto r=servicoListarProducoes(db,itens);if(!r.sucesso){responderJson(res,erroJson("RELATORIO_ERRO",r.mensagem),500);return;}std::ostringstream csv;csv<<"ID;Talhao;Cultura;Area;DataPlantio;Status\n";for(const auto &p:itens)csv<<p.id<<';'<<p.nomeTalhao<<';'<<p.cultura<<';'<<p.area<<';'<<p.dataPlantio<<';'<<p.status<<'\n';res.set_header("Content-Disposition","attachment; filename=talhion_producoes.csv");res.set_content(csv.str(),"text/csv; charset=utf-8");});
    servidor.Get("/api/relatorios/download/txt",[db](const httplib::Request &req,httplib::Response &res){if(!autorizar(req,res,db))return;auto r=servicoExportarRelatorioTXT(db);if(!r.sucesso){responderJson(res,erroJson("RELATORIO_ERRO",r.mensagem),500);return;}std::string dados=lerArquivo("relatorio_fazenda.txt");if(dados.empty()){responderJson(res,erroJson("ARQUIVO_NAO_ENCONTRADO","Relatorio TXT nao encontrado no diretorio de execucao."),500);return;}res.set_header("Content-Disposition","attachment; filename=relatorio_fazenda.txt");res.set_content(dados,"text/plain; charset=utf-8");});

    servidor.set_error_handler([](const httplib::Request &,httplib::Response &res){if(res.status==404)responderJson(res,erroJson("ENDPOINT_NAO_ENCONTRADO","Endpoint nao encontrado."),404);});

    servidor.listen(host, porta);
}
