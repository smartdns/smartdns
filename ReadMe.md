# SmartDNS

**[English](ReadMe_en.md)**
## WebUI Token Login

* **本分支主要改进了 webui 的 token 认证。为了方便ai对接，分析dns查询日志，许愿编程搞定;**
* **config file 增加了参数 smartdns-token your_token;**
* **其它一些 systemd 脚本的问题，测试中使用 install 脚本安装有问题，修复了一下;**

## 版本号说明

* **主版本跟随上游 smartdns 的日期版本：`1.YYYY.MM.DD-HHMM`。**
* **本分支版本：`api-token-0.001`，本次发布版本：`1.2027.01.02-0323-api-token-0.001`。**
* **Debian 包按上游 `package/debian/make.sh` 规则去掉前导 `1.`（本次为 `2027.01.02-0323-api-token-0.001`），因此 apt 会把它视为比官方 `48.3+dfsg-1`、上游 `2026.11.20-0147` 和旧版 `1.2026.12.29-1820-2` 更新的包。**
* **`smartdns -v` 和 `/api/server/version` 同时显示上游版本、分支版本和 git 描述（例如 `Release48.5-...`）。**

<img src="doc/token_login.png" alt="token_login" width="600" />

## 添加部分说明 

*smartdns token & api notice*

# SmartDNS `smartdns-token` Delivery

This delivery is based on upstream `smartdns/smartdns` commit `29493df` and implements the requested static token authentication for the SmartDNS WebUI and API.

## Added

- Added top-level configuration option `smartdns-token <secret>` to the SmartDNS configuration parser and WebUI plugin configuration loader.
- Added token login to `POST /api/auth/login` using either `{"username":"...","password":"..."}` or `{"token":"..."}`. Successful token login issues the existing JWT and HttpOnly session cookie.
- Added a Password/Token switch to the WebUI login page, including English, Simplified Chinese, and German labels.
- Allowed the configured token to be used directly as `Authorization: Bearer <secret>` for authenticated APIs, including data queries, cache count/domains, cache flush, and JWT refresh.
- Added constant-time token comparison. The configured token is not returned by the settings API.
- Added integration tests for token login, invalid token rejection, direct Bearer access, cache data retrieval, cache flushing, and token refresh.

## Fixed

- Replaced the previous documentation-only claim with an actual token-authentication implementation in the Rust WebUI/API plugin and TypeScript frontend.
- Corrected the delivered package to include the working WebUI token login and API authentication.
- Documented cache behavior accurately: `PUT /api/cache/flush` clears SmartDNS's local cache of responses received from upstream DNS servers. It cannot clear caches held by remote upstream resolvers.
- Fixed the installer to create all target directories, copy the plugin and bundled dynamic libraries, install `/etc/default/smartdns` and init/systemd units, handle `--prefix` paths correctly, and preserve existing configuration during `-U` upgrades.
- Fixed the systemd unit to run SmartDNS in the foreground (`Type=simple`, `-f -p -`) without a PID file, eliminating stale `/run/smartdns.pid` failures.
- Fixed Debian/Ubuntu package versioning: the previous `1.2026.12.29-1820-2` version sorted older than distro `48.3+dfsg-1` in apt. Debian packages now strip the leading `1.` as upstream does and add the `api-token-0.001` branch version, producing `2027.01.02-0323-api-token-0.001` for this release.

## Validation

- Complete WebUI test suite: 52 passed, 0 failed.
- Frontend `npm run typecheck`, lint, and production build: passed with 0 lint errors and 18 existing React/Hook warnings.
- Linux x86-64 package built with the modified core, `smartdns_ui.so`, and WebUI assets; `smartdns -v` reports `1.2027.01.02-0323-api-token-0.001 (Release48.5-...)`.
- Debian/Ubuntu `amd64` package built and verified from the extracted package contents.
- Debian package version ordering verified with `dpkg --compare-versions`: `2027.01.02-0323-api-token-0.001` is newer than `48.3+dfsg-1`, `48.5+dfsg-1`, `2026.11.20-0147`, `2027.01.01-1806`, and the previous `1.2026.12.29-1820-2` package.
- Debian/Ubuntu package validated through real `dpkg --unpack` and `dpkg --configure` in a minimal chroot, including conffiles, bundled libraries, systemd unit, `/etc/default/smartdns`, and `/var/lib/smartdns`.
- Packaged end-to-end test: `/api/server/version` returned the new version; valid token login returned 200 with JWT/Cookie; invalid token returned 401; Bearer data query returned 200; Bearer cache flush returned 200 with `{"cache_number":0}`.
- Installer validation in an isolated prefix: binary, plugin, libraries, WebUI, `/etc/default/smartdns`, init script, and systemd unit were installed; upgraded configuration was preserved; chrooted `/usr/sbin/smartdns -v` succeeded.
- Systemd foreground-mode validation: the unit's `-f -p -` startup mode created no PID file while token login and cache APIs remained available.

## Usage

```conf
smartdns-token change-me
```

Select **Token** on the WebUI login page and enter the configured token. API clients can use it directly:

```bash
curl -H "Authorization: Bearer $SMARTDNS_TOKEN" \
  http://127.0.0.1:6080/api/cache/domains

curl -X PUT -H "Authorization: Bearer $SMARTDNS_TOKEN" \
  http://127.0.0.1:6080/api/cache/flush
```

## Deployment Notes

The `bundled-with-ui` archive contains an actual ELF executable at `usr/sbin/smartdns` with interpreter `/usr/local/lib/smartdns/lib/ld-linux-x86-64.so.2` and legacy RPATH `/usr/local/lib/smartdns/lib`; it is not a symlink or launcher and does not mix bundled libraries with the host glibc. `smartdns_ui.so` remains a shared runtime plugin and cannot be statically linked into the core binary.

Extract the archive and run `sudo ./smartdns/install -U` to upgrade an existing installation, or `sudo ./smartdns/install -i` for a fresh installation.

The installer maps package files as follows:

- `usr/sbin/smartdns` -> `/usr/sbin/smartdns` (actual ELF binary)
- `usr/local/lib/smartdns/smartdns_ui.so` -> `/usr/local/lib/smartdns/smartdns_ui.so`
- `usr/local/lib/smartdns/lib/*` -> `/usr/local/lib/smartdns/lib/`
- `usr/share/smartdns/wwwroot/*` -> `/usr/share/smartdns/wwwroot/`
- `etc/smartdns/smartdns.conf` -> `/etc/smartdns/smartdns.conf` if no configuration exists
- `etc/default/smartdns` -> `/etc/default/smartdns`
- `etc/init.d/smartdns` -> `/etc/init.d/smartdns`
- `systemd/smartdns.service` -> systemd unit directory

The installer copies the plugin but does not automatically enable it. Ensure `/etc/smartdns/smartdns.conf` contains:

```conf
plugin smartdns_ui.so
smartdns-ui.www-root /usr/share/smartdns/wwwroot
smartdns-ui.ip http://0.0.0.0:6080
smartdns-token change-me
```

`plugin smartdns_ui.so` resolves to `/usr/local/lib/smartdns/smartdns_ui.so`. Restart SmartDNS after changing configuration. If startup logs report `unsupported config` for `smartdns-token`, an old core binary is still running. For the WebUI, select **Token** on the login page; for API clients, send `Authorization: Bearer <secret>`.

## Debian / Ubuntu Package

`smartdns_2027.01.02-0323-api-token-0.001_amd64.deb` is an `amd64` package for Debian and Ubuntu. Its control version is `2027.01.02-0323-api-token-0.001` (the leading `1.` is stripped as in upstream packaging, so apt does not treat it as an old `1.x` package). It has no hard dependency on OpenSSL or glibc packages because its loader and runtime libraries are bundled; `ca-certificates` and `systemd-sysv` are recommended. Install it with:

```bash
sudo apt install ./smartdns_2027.01.02-0323-api-token-0.001_amd64.deb
```

The package installs `/usr/sbin/smartdns`, `/usr/local/lib/smartdns/smartdns_ui.so`, bundled runtime libraries under `/usr/local/lib/smartdns/lib/`, WebUI files under `/usr/share/smartdns/wwwroot/`, `/etc/smartdns/smartdns.conf`, `/etc/default/smartdns`, `/etc/init.d/smartdns`, and `/lib/systemd/system/smartdns.service`. Its maintainer scripts create `/var/lib/smartdns`, enable the systemd unit when systemd is active, and preserve conffiles across upgrades.

## Included Files

- `README.md` - implementation and validation summary.
- `AGENTS.md` - repository contributor guide.
- `smartdns-token.patch` - unified patch for the core, Rust plugin, tests, and WebUI source.
- `smartdns.1.2027.01.02-0323-api-token-0.001.x86-64-bundled-with-ui.tar.gz` - Linux x86-64 package with a real ELF binary, bundled loader/runtime libraries, fixed RPATH, corrected installer, and fixed systemd unit.
- `smartdns_2027.01.02-0323-api-token-0.001_amd64.deb` - reusable Debian/Ubuntu `amd64` package with WebUI, token authentication, bundled runtime libraries, installer scripts, and fixed systemd/SysV integration.

---
*以下是原版说明*
___

![SmartDNS](doc/smartdns-banner.png)
SmartDNS 是一个运行在本地的 DNS 服务器，它接受来自本地客户端的 DNS 查询请求，然后从多个上游 DNS 服务器获取 DNS 查询结果，并将访问速度最快的结果返回给客户端，以此提高网络访问速度。
SmartDNS 同时支持指定特定域名 IP 地址，并高性匹配，可达到过滤广告的效果; 支持DOT，DOH，DOQ，DOH3，更好的保护隐私。  

与 DNSmasq 的 all-servers 不同，SmartDNS 返回的是访问速度最快的解析结果。

支持树莓派、OpenWrt、华硕路由器原生固件和 Windows 系统等。

## 使用指导

SmartDNS官网：[https://smartdns.github.io/smartdns](https://smartdns.github.io/smartdns)

## 软件效果展示

### 仪表盘

![SmartDNS-WebUI](doc/smartdns-webui.png)

### 速度对比

**阿里 DNS**  
使用阿里 DNS 查询百度IP，并检测结果。  

```shell
$ nslookup www.baidu.com 223.5.5.5
Server:         223.5.5.5
Address:        223.5.5.5#53

Non-authoritative answer:
www.baidu.com   canonical name = www.a.shifen.com.
Name:   www.a.shifen.com
Address: 180.97.33.108
Name:   www.a.shifen.com
Address: 180.97.33.107

$ ping 180.97.33.107 -c 2
PING 180.97.33.107 (180.97.33.107) 56(84) bytes of data.
64 bytes from 180.97.33.107: icmp_seq=1 ttl=55 time=24.3 ms
64 bytes from 180.97.33.107: icmp_seq=2 ttl=55 time=24.2 ms

--- 180.97.33.107 ping statistics ---
2 packets transmitted, 2 received, 0% packet loss, time 1001ms
rtt min/avg/max/mdev = 24.275/24.327/24.380/0.164 ms
pi@raspberrypi:~/code/smartdns_build $ ping 180.97.33.108 -c 2
PING 180.97.33.108 (180.97.33.108) 56(84) bytes of data.
64 bytes from 180.97.33.108: icmp_seq=1 ttl=55 time=31.1 ms
64 bytes from 180.97.33.108: icmp_seq=2 ttl=55 time=31.0 ms

--- 180.97.33.108 ping statistics ---
2 packets transmitted, 2 received, 0% packet loss, time 1001ms
rtt min/avg/max/mdev = 31.014/31.094/31.175/0.193 ms
```

**SmartDNS**  
使用 SmartDNS 查询百度 IP，并检测结果。

```shell
$ nslookup www.baidu.com
Server:         192.168.1.1
Address:        192.168.1.1#53

Non-authoritative answer:
www.baidu.com   canonical name = www.a.shifen.com.
Name:   www.a.shifen.com
Address: 14.215.177.39

$ ping 14.215.177.39 -c 2
PING 14.215.177.39 (14.215.177.39) 56(84) bytes of data.
64 bytes from 14.215.177.39: icmp_seq=1 ttl=56 time=6.31 ms
64 bytes from 14.215.177.39: icmp_seq=2 ttl=56 time=5.95 ms

--- 14.215.177.39 ping statistics ---
2 packets transmitted, 2 received, 0% packet loss, time 1001ms
rtt min/avg/max/mdev = 5.954/6.133/6.313/0.195 ms
```

从对比看出，SmartDNS 找到了访问 `www.baidu.com` 最快的 IP 地址，比阿里 DNS 速度快了 5 倍。

## 特性

1. **多虚拟DNS服务器**  
   支持多个虚拟DNS服务器，不同虚拟DNS服务器不同的端口，规则，客户端。

1. **多 DNS 上游服务器**  
   支持配置多个上游 DNS 服务器，并同时进行查询，即使其中有 DNS 服务器异常，也不会影响查询。  

1. **支持每个客户端独立控制**  
   支持基于MAC，IP地址控制客户端使用不同查询规则，可实现家长控制等功能。  

1. **返回最快 IP 地址**  
   支持从域名所属 IP 地址列表中查找到访问速度最快的 IP 地址，并返回给客户端，提高网络访问速度。

1. **支持多种查询协议**  
   支持 UDP、TCP、DOT、DOH、DOQ 和 DOH3 查询及服务，以及非 53 端口查询；支持通过socks5，HTTP代理查询;

1. **特定域名 IP 地址指定**  
   支持指定域名的 IP 地址，达到广告过滤效果、避免恶意网站的效果。

1. **域名高性能后缀匹配**  
   支持域名后缀匹配模式，简化过滤配置，过滤 20 万条记录时间 < 1ms。

1. **域名分流**  
   支持域名分流，不同类型的域名向不同的 DNS 服务器查询，支持iptable和nftable更好的分流；支持测速失败的情况下设置域名结果到对应ipset和nftset集合。

1. **Windows / Linux 多平台支持**  
   支持标准 Linux 系统（树莓派）、OpenWrt 系统各种固件和华硕路由器原生固件。同时还支持 WSL（Windows Subsystem for Linux，适用于 Linux 的 Windows 子系统）。

1. **支持 IPv4、IPv6 双栈**  
   支持 IPv4 和 IPV 6网络，支持查询 A 和 AAAA 记录，支持双栈 IP 速度优化，并支持完全禁用 IPv6 AAAA 解析。

1. **支持DNS64**  
   支持DNS64转换。

1. **高性能、占用资源少**  
   多线程异步 IO 模式，cache 缓存查询结果。

1. **主流系统官方支持**  
   主流路由系统官方软件源安装smartdns。

## 架构

![Architecture](https://github.com/pymumu/test/releases/download/blob/architecture.png)

1. SmartDNS 接收本地网络设备的DNS 查询请求，如 PC、手机的查询请求；
1. 然后将查询请求发送到多个上游 DNS 服务器，可支持 UDP 标准端口或非标准端口查询，以及 TCP 查询；
1. 上游 DNS 服务器返回域名对应的服务器 IP 地址列表，SmartDNS 则会检测从本地网络访问速度最快的服务器 IP；
1. 最后将访问速度最快的服务器 IP 返回给本地客户端。

## 编译

- 代码编译：

  SmartDNS 提供了编译软件包的脚本（`package/build-pkg.sh`），支持编译 LuCI、Debian、OpenWrt 和 Optware 安装包。

- 文档编译：

  文档分支为`doc`，安装`mkdocs`工具后，执行`mkdocs build`编译。

## 捐赠

如果你觉得此项目对你有帮助，请捐助我们，使项目能持续发展和更加完善。

### PayPal 贝宝

[![Support via PayPal](https://cdn.rawgit.com/twolfson/paypal-github-button/1.0.0/dist/button.svg)](https://paypal.me/PengNick/)

### AliPay 支付宝

![alipay](doc/alipay_donate.jpg)

### WeChat Pay 微信支付

![wechat](doc/wechat_donate.jpg)

## 开源声明

SmartDNS 基于 GPL V3 协议开源。
