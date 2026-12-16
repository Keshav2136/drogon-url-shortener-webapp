#include <drogon/drogon.h>
#include "UrlStore.h"
#include "WebUi.h"
using namespace drogon;
static UrlStore store;
static Json::Value toJson(const ShortUrl& s){Json::Value j;j["code"]=s.code;j["url"]=s.url;j["clicks"]=(Json::Int64)s.clicks;j["shortPath"]="/r/"+s.code;return j;}
static HttpResponsePtr jsonResp(const Json::Value& j,HttpStatusCode c=k200OK){auto r=HttpResponse::newHttpJsonResponse(j);r->setStatusCode(c);return r;}
static HttpResponsePtr err(const std::string& m,HttpStatusCode c){Json::Value j;j["error"]=m;return jsonResp(j,c);}
static HttpResponsePtr htmlResp() {
    auto resp = HttpResponse::newHttpResponse();
    resp->setContentTypeCode(CT_TEXT_HTML);
    resp->setBody(webui::indexHtml());
    return resp;
}
int main(int argc,char* argv[]){
 int port=argc>1?std::stoi(argv[1]):8090;
 app().registerHandler("/",
        [](const HttpRequestPtr&, std::function<void(const HttpResponsePtr&)>&& cb) {
            cb(htmlResp());
        }, {Get});

    app().registerHandler("/healthz",[](const HttpRequestPtr&,std::function<void(const HttpResponsePtr&)>&& cb){Json::Value j;j["status"]="ok";cb(jsonResp(j));},{Get});
 app().registerHandler("/urls",[](const HttpRequestPtr& req,std::function<void(const HttpResponsePtr&)>&& cb){
   if(req->method()==Post){auto json=req->getJsonObject(); if(!json||!(*json)["url"].isString()) return cb(err("url required (http/https)",k400BadRequest));
     std::string alias=(*json)["alias"].isString()?(*json)["alias"].asString():"";
     auto s=store.create((*json)["url"].asString(),alias);
     if(!s) return cb(err("invalid url or alias already taken",k409Conflict));
     return cb(jsonResp(toJson(*s),k201Created));}
   Json::Value arr(Json::arrayValue); for(auto& s:store.list()) arr.append(toJson(s)); cb(jsonResp(arr));
 },{Get,Post});
 app().registerHandler("/r/{code}",[](const HttpRequestPtr&,std::function<void(const HttpResponsePtr&)>&& cb,std::string code){
   auto s=store.resolve(code); if(!s) return cb(err("code not found",k404NotFound));
   auto r=HttpResponse::newRedirectionResponse(s->url); cb(r);
 },{Get});
 app().registerHandler("/urls/{code}",[](const HttpRequestPtr& req,std::function<void(const HttpResponsePtr&)>&& cb,std::string code){
   if(req->method()==Delete) return cb(store.erase(code)?jsonResp(Json::Value("deleted")):err("code not found",k404NotFound));
   auto s=store.stats(code); cb(s?jsonResp(toJson(*s)):err("code not found",k404NotFound));
 },{Get,Delete});
 app().addListener("127.0.0.1",port).setThreadNum(2).run(); return 0;
}
