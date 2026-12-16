#include <drogon/drogon.h>
#include "UrlStore.h"
#include "WebUi.h"
#include <iostream>
#include <memory>
#include "AuthConfig.h"
#include "DbConfig.h"
#ifdef WITH_POSTGRES
#include "PostgresStore.h"
#endif
using namespace drogon;
static UrlStore store;


static const authconfig::Config authConfig = authconfig::fromEnv();
#ifdef WITH_POSTGRES
static std::unique_ptr<UrlPostgresStore> pg;
#endif

static bool authorized(const HttpRequestPtr& req) {
    return authconfig::authorized(authConfig, req->getHeader("x-api-key"),
                                  req->getHeader("authorization"));
}
static void persistUpsert(const ShortUrl& item) {
#ifdef WITH_POSTGRES
    if (pg && !pg->upsert(item))
        std::cerr << "postgres upsert failed: " << pg->lastError() << "\n";
#else
    (void)item;
#endif
}
static void persistErase(const std::string& code) {
#ifdef WITH_POSTGRES
    if (pg && !pg->erase(code))
        std::cerr << "postgres delete failed: " << pg->lastError() << "\n";
#else
    (void)code;
#endif
}
// Reads DATABASE_URL/PG* + APP_API_KEY state, hydrates the in-memory store
// from Postgres when enabled and reachable, and logs the active mode.
static void initStorage() {
    if (authConfig.enabled())
        std::cerr << "auth: APP_API_KEY set; mutating endpoints require X-Api-Key\n";
    const dbconfig::Config cfg = dbconfig::fromEnv();
    if (!cfg.enabled) {
        std::cerr << "storage: in-memory (default; build with -DWITH_POSTGRES=ON and "
                     "set DATABASE_URL or PG* for Postgres)\n";
        return;
    }
#ifdef WITH_POSTGRES
    pg = std::make_unique<UrlPostgresStore>(cfg.connectionString);
    if (!pg->ok() || !pg->ensureSchema()) {
        std::cerr << "storage: Postgres unavailable (" << pg->lastError()
                  << "); continuing in-memory\n";
        pg.reset();
        return;
    }
    std::size_t loaded = 0;
    for (const auto& item : pg->loadAll())
        if (store.load(item)) ++loaded;
    std::cerr << "storage: Postgres via " << cfg.source << " (" << loaded
              << " short urls loaded)\n";
#else
    std::cerr << "storage: " << cfg.source
              << " set but built without -DWITH_POSTGRES=ON; using in-memory\n";
#endif
}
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
 initStorage();
 app().registerHandler("/",
        [](const HttpRequestPtr&, std::function<void(const HttpResponsePtr&)>&& cb) {
            cb(htmlResp());
        }, {Get});

    app().registerHandler("/healthz",[](const HttpRequestPtr&,std::function<void(const HttpResponsePtr&)>&& cb){Json::Value j;j["status"]="ok";cb(jsonResp(j));},{Get});
 app().registerHandler("/urls",[](const HttpRequestPtr& req,std::function<void(const HttpResponsePtr&)>&& cb){
   if(req->method()==Post){if (!authorized(req)) return cb(err("unauthorized: valid X-Api-Key required", k401Unauthorized)); auto json=req->getJsonObject(); if(!json||!(*json)["url"].isString()) return cb(err("url required (http/https)",k400BadRequest));
     std::string alias=(*json)["alias"].isString()?(*json)["alias"].asString():"";
     auto s=store.create((*json)["url"].asString(),alias);
     if(!s) return cb(err("invalid url or alias already taken",k409Conflict));
     persistUpsert(*s);
     return cb(jsonResp(toJson(*s),k201Created));}
   Json::Value arr(Json::arrayValue); for(auto& s:store.list()) arr.append(toJson(s)); cb(jsonResp(arr));
 },{Get,Post});
 app().registerHandler("/r/{code}",[](const HttpRequestPtr&,std::function<void(const HttpResponsePtr&)>&& cb,std::string code){
   auto s=store.resolve(code); if(!s) return cb(err("code not found",k404NotFound));
   persistUpsert(*s);  // persist incremented click count; redirect stays public
   auto r=HttpResponse::newRedirectionResponse(s->url); cb(r);
 },{Get});
 app().registerHandler("/urls/{code}",[](const HttpRequestPtr& req,std::function<void(const HttpResponsePtr&)>&& cb,std::string code){
   if(req->method()==Delete){if (!authorized(req)) return cb(err("unauthorized: valid X-Api-Key required", k401Unauthorized)); bool erased=store.erase(code); if(erased) persistErase(code); return cb(erased?jsonResp(Json::Value("deleted")):err("code not found",k404NotFound));}
   auto s=store.stats(code); cb(s?jsonResp(toJson(*s)):err("code not found",k404NotFound));
 },{Get,Delete});
 app().addListener("127.0.0.1",port).setThreadNum(2).run(); return 0;
}
