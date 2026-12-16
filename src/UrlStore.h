#pragma once
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

struct ShortUrl { std::string code; std::string url; long long clicks=0; };

/** Thread-safe in-memory URL shortener store. Pure logic, no Drogon. */
class UrlStore {
  public:
    std::optional<ShortUrl> create(const std::string& url, const std::string& alias="") {
        if (!validUrl(url)) return std::nullopt;
        std::lock_guard<std::mutex> lock(mu_);
        std::string code = alias;
        if (!code.empty()) {
            if (!validCode(code) || byCode_.count(code)) return std::nullopt;
        } else {
            do { code = encode(nextId_++); } while (byCode_.count(code));
        }
        ShortUrl s{code, url, 0};
        byCode_[code]=s;
        return s;
    }
    std::optional<ShortUrl> resolve(const std::string& code) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it=byCode_.find(code);
        if (it==byCode_.end()) return std::nullopt;
        it->second.clicks++;
        return it->second;
    }
    std::optional<ShortUrl> stats(const std::string& code) const {
        std::lock_guard<std::mutex> lock(mu_);
        auto it=byCode_.find(code);
        if (it==byCode_.end()) return std::nullopt;
        return it->second;
    }
    std::vector<ShortUrl> list() const {
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<ShortUrl> out;
        for (auto& kv: byCode_) out.push_back(kv.second);
        return out;
    }
    bool erase(const std::string& code) {
        std::lock_guard<std::mutex> lock(mu_);
        return byCode_.erase(code)>0;
    }
    // Hydrate one persisted link at startup (Postgres load); keeps code+clicks.
    bool load(const ShortUrl& s) {
        if (!validUrl(s.url) || !validCode(s.code) || s.clicks < 0) return false;
        std::lock_guard<std::mutex> lock(mu_);
        if (byCode_.count(s.code)) return false;
        byCode_[s.code] = s;
        return true;
    }
    static bool validUrl(const std::string& u){
        return (u.rfind("http://",0)==0 || u.rfind("https://",0)==0) && u.size()>10 && u.size()<=2048;
    }
    static bool validCode(const std::string& c){
        if(c.empty()||c.size()>32) return false;
        for(char ch:c) if(!(isalnum((unsigned char)ch)||ch=='-'||ch=='_')) return false;
        return true;
    }
    static std::string encode(long long n){
        static const char* a="0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
        if(n==0) return "0";
        std::string s; while(n>0){s=a[n%62]+s;n/=62;} return s;
    }
  private:
    mutable std::mutex mu_;
    std::unordered_map<std::string,ShortUrl> byCode_;
    long long nextId_=1000;
};
