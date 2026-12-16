-- Schema for optional Postgres persistence (see README).
-- The app also runs this DDL itself on startup; this file is for
-- docker-compose init and for hosted Postgres (e.g. Supabase SQL editor).
-- Ids are assigned by the app (single instance), hence no SERIAL/IDENTITY.

CREATE TABLE IF NOT EXISTS short_urls (
    code   TEXT PRIMARY KEY,
    url    TEXT NOT NULL,
    clicks BIGINT NOT NULL DEFAULT 0 CHECK (clicks >= 0)
);
