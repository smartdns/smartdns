# Repository Guidelines

## Project Structure & Module Organization

SmartDNS is a C DNS server. Core sources are in `src/` and grouped by responsibility, including `src/dns_conf/`, `src/dns_client/`, and `src/utils/`. Plugins are under `plugin/`; the WebUI and REST server live in `plugin/smartdns-ui/` and use Rust. The default configuration is `etc/smartdns/smartdns.conf`, tests are in `test/cases/`, documentation is in `doc/`, and packaging files are in `package/`.

## SmartDNS WebUI & API Requirements

- WebUI login supports password or token authentication. Configure `smartdns-token <secret>` in `etc/smartdns/smartdns.conf`, never commit a real token, and do not expose it in settings responses. API clients may use it as `Authorization: Bearer <token>`.
- Expose runtime data through authenticated `/api/*` routes, including `GET /api/domain`, `GET /api/client`, `GET /api/cache/count`, and `GET /api/cache/domains`.
- Protect `PUT /api/cache/flush` with the same authentication. It clears SmartDNS's local cache of responses obtained from upstream DNS servers; it cannot flush caches inside those remote servers.

Example configuration and requests:

```conf
smartdns-token change-me
```

```bash
curl -H "Authorization: Bearer $SMARTDNS_TOKEN" http://127.0.0.1:6080/api/cache/domains
curl -X PUT -H "Authorization: Bearer $SMARTDNS_TOKEN" http://127.0.0.1:6080/api/cache/flush
```

## Build, Test, and Development Commands

Build the server and WebUI plugin from the repository root:

```bash
make all -j4
make WITH_UI=1 -j4
```

Run the core and WebUI test suites:

```bash
make -C test test -j8
EXTRA_CFLAGS=-fPIC make -C plugin/smartdns-ui test -j8
```

Build prerequisites are `make`, a C/C++ compiler, and Rust with Cargo. Use `make clean` before a clean build. The frontend in `smartdns/smartdns-webui` uses `npm run dev`, `npm run build`, `npm run lint`, `npm run typecheck`, and `npm run format:check`.

## Coding Style & Naming Conventions

Follow `.clang-format` and `.clang-tidy`: LLVM base, four-space indentation, 120-column lines, and Linux brace placement. Use descriptive C names and separate transport, configuration, cache, and plugin responsibilities. In Rust, run `cargo fmt` and follow existing module naming; in TypeScript, use the configured ESLint and Prettier settings.

## Versioning

- The main version follows upstream SmartDNS' date-based release version (`1.YYYY.MM.DD-HHMM`).
- The branch version is appended by `package/version.sh` (currently `api-token-0.001`), producing versions such as `1.2027.01.02-0323-api-token-0.001`.
- Debian packaging strips the leading `1.` as upstream `package/debian/make.sh` does, so apt compares `YYYY.MM.DD-HHMM-api-token-0.001` against distribution versions such as `48.3+dfsg-1` instead of treating `1.x` as older than `48.x`.
- `smartdns -v` and `GET /api/server/version` show the combined version and the git describe entry.

## Testing Guidelines

Core regression tests use GoogleTest files named `test/cases/test-*.cc`; Rust WebUI tests run through Cargo. No coverage threshold is configured. Add focused tests for token authentication, API authorization, data retrieval, and cache flushing.

## Commit & Pull Request Guidelines

Recent history uses concise imperative subjects, usually scoped as `area: outcome`, with occasional Conventional Commits such as `feat(webui): ...`. Example: `dns_cache: flush upstream entries through the API`.

Describe the user-visible behavior, list commands run, and link the related issue. Include request/response examples for API changes and screenshots for visible WebUI changes.
