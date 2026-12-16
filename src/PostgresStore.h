#pragma once
// Optional Postgres persistence via libpq. This header is included only
// when the app is built with -DWITH_POSTGRES=ON (see CMakeLists.txt); the
// default build never sees it and needs no libpq headers.
//
// Model: write-through dual-write. The in-memory store remains the runtime
// source of truth; loadAll() hydrates it at startup and upsert()/erase()
// mirror each successful mutation. All queries are parameterized
// (PQexecParams, no named prepared statements, so transaction-mode
// poolers such as Supabase's are usable). One connection, mutex-guarded;
// no pooling/reconnect. Failures return false and set lastError(); the
// caller logs and keeps serving from memory.
#include <libpq-fe.h>
#include <mutex>
#include <string>
#include <vector>
#include "UrlStore.h"

class UrlPostgresStore {
  public:
    explicit UrlPostgresStore(const std::string& connectionString)
        : conn_(PQconnectdb(connectionString.c_str())) {}
    ~UrlPostgresStore() { if (conn_) PQfinish(conn_); }
    UrlPostgresStore(const UrlPostgresStore&) = delete;
    UrlPostgresStore& operator=(const UrlPostgresStore&) = delete;

    bool ok() const { return conn_ && PQstatus(conn_) == CONNECTION_OK; }
    std::string lastError() const {
        std::lock_guard<std::mutex> lock(mu_);
        return lastError_;
    }
    bool ensureSchema() {
        std::lock_guard<std::mutex> lock(mu_);
        return execLocked(kSchema, {});
    }

    std::vector<ShortUrl> loadAll() {
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<ShortUrl> out;
        PGresult* res = queryLocked(
            "SELECT code, url, clicks FROM short_urls ORDER BY code", {});
        if (!res) return out;
        for (int i = 0; i < PQntuples(res); ++i)
            out.push_back(ShortUrl{cell(res, i, 0), cell(res, i, 1),
                                   std::stoll(cell(res, i, 2))});
        PQclear(res);
        return out;
    }
    // Also used after a redirect, to persist the incremented click count.
    bool upsert(const ShortUrl& s) {
        std::lock_guard<std::mutex> lock(mu_);
        return execLocked(
            "INSERT INTO short_urls (code, url, clicks) VALUES ($1, $2, $3) "
            "ON CONFLICT (code) DO UPDATE SET url = EXCLUDED.url, "
            "clicks = EXCLUDED.clicks",
            {s.code, s.url, std::to_string(s.clicks)});
    }
    bool erase(const std::string& code) {
        std::lock_guard<std::mutex> lock(mu_);
        return execLocked("DELETE FROM short_urls WHERE code = $1", {code});
    }

  private:
    // Caller must hold mu_. Returns false and records lastError_ on failure.
    bool execLocked(const char* sql, const std::vector<std::string>& params) {
        if (!ok()) { lastError_ = conn_ ? PQerrorMessage(conn_) : "no connection"; return false; }
        std::vector<const char*> values;
        values.reserve(params.size());
        for (const auto& p : params) values.push_back(p.c_str());
        PGresult* res = PQexecParams(conn_, sql, static_cast<int>(values.size()),
                                     nullptr, values.data(), nullptr, nullptr, 0);
        const ExecStatusType status = res ? PQresultStatus(res) : PGRES_FATAL_ERROR;
        if (res) PQclear(res);
        if (status != PGRES_COMMAND_OK && status != PGRES_TUPLES_OK) {
            lastError_ = PQerrorMessage(conn_);
            return false;
        }
        return true;
    }
    // Caller must hold mu_. Returns nullptr on failure (lastError_ set).
    PGresult* queryLocked(const char* sql, const std::vector<std::string>& params) {
        if (!ok()) { lastError_ = conn_ ? PQerrorMessage(conn_) : "no connection"; return nullptr; }
        std::vector<const char*> values;
        values.reserve(params.size());
        for (const auto& p : params) values.push_back(p.c_str());
        PGresult* res = PQexecParams(conn_, sql, static_cast<int>(values.size()),
                                     nullptr, values.data(), nullptr, nullptr, 0);
        if (!res || PQresultStatus(res) != PGRES_TUPLES_OK) {
            lastError_ = PQerrorMessage(conn_);
            if (res) PQclear(res);
            return nullptr;
        }
        return res;
    }
    static std::string cell(PGresult* res, int row, int col) {
        return PQgetisnull(res, row, col) ? std::string() : PQgetvalue(res, row, col);
    }

    PGconn* conn_;
    mutable std::mutex mu_;
    std::string lastError_;
    static constexpr const char* kSchema = R"SQL(
CREATE TABLE IF NOT EXISTS short_urls (
    code   TEXT PRIMARY KEY,
    url    TEXT NOT NULL,
    clicks BIGINT NOT NULL DEFAULT 0 CHECK (clicks >= 0)
);
)SQL";
};
