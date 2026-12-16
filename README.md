# URL Shortener Web App (C++ / Drogon)

Drogon 1.9 / C++17 URL shortener web application with a JSON API. Store logic is a pure header
(`src/UrlStore.h`, thread-safe, Base62 codes, no Drogon dependency)
with its own test.

## Build and run
```sh
cmake -B build -DCMAKE_PREFIX_PATH=/path/to/drogon-install
cmake --build build
./build/store_test && ./build/web_ui_test             # unit test
./build/url_shortener_api 8090 # http://127.0.0.1:8090
```

## Web UI
Open `http://127.0.0.1:<port>/` in a browser: an HTML page (embedded in
`src/WebUi.h`, inline CSS/JS, no external assets) served by Drogon at
`GET /`. From the page you can shorten URLs with optional alias, copy short links, see click counts, delete links. The page calls the JSON endpoints
below with `fetch()`, so the API is unchanged and still usable directly.

## Endpoints
- `GET /` web UI (HTML)
- `GET /healthz`
- `POST /urls` `{"url":"https://example.com","alias":"my-link"}` -> 201 (alias optional, 409 if taken)
- `GET /r/{code}` -> 302 redirect, counts a click
- `GET /urls` list, `GET /urls/{code}` stats, `DELETE /urls/{code}`

## Honest limits
Starter-grade: in-memory (links lost on restart), no auth, no expiry,
binds 127.0.0.1 only. Not production.
