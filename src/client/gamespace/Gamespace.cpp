#include "Gamespace.h"
#include "GsAes.h"
#include "../Minecraft.h"
#include "../Stats.h"
#include "../Achievements.h"
#include "../../locale/I18n.h"
#include <string>
#include <vector>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cctype>

#ifdef WIN32
#include <windows.h>
#include <wininet.h>
#include "PngUtil.h"
#pragma comment(lib, "wininet.lib")

// Cookie solved from the host's "aes.js" browser check (sent as "Cookie: __test=..."); shared with GamespaceWinHttp.cpp
std::string gsCookie;

bool gsWinHttpRequest(const std::string& url, const std::string* body, const char* contentType, std::string& out, std::string& err, unsigned long& winErr);

bool gsRawHttpRequest(const std::string& url, const std::string* body, const char* contentType, std::string& out, std::string& err, std::string& diag);

namespace {

const char* DEFAULT_URL = "https://gamespace.gt.tc/";
const unsigned int MAX_SHOT = 5 * 1024 * 1024; // keep in sync with config.php (max_shot)
const unsigned int MAX_BLOB = 8 * 1024 * 1024; // keep in sync with config.php (max_blob)

enum Op { OP_LOGIN, OP_REGISTER, OP_SYNC, OP_UPLOAD, OP_DOWNLOAD, OP_REFRESH, OP_TRANSFER, OP_PING };

struct Task {
	Op op;
	std::string user, pass;
	std::string worldsDir, shotsDir;
	bool levelOpen;
	bool shots;                 // include screenshots in sync / upload all / download all
	std::vector<GsItem> sel;    // OP_TRANSFER: the chosen items
	bool selUp;
	bool playing;               // OP_PING: a world is open right now
	bool quiet;                 // OP_REFRESH: do not touch the status line
};

CRITICAL_SECTION g_cs;
bool g_csInit = false;
std::string g_user, g_token, g_url = DEFAULT_URL, g_root, g_cfgFile, g_worldsDir;
bool g_auto = false;
bool g_shots = false;
std::vector<GsItem> g_items;
bool g_itemsReady = false;
bool g_busy = false;
bool g_rerun = false;
HANDLE g_thread = NULL;
DWORD g_lastWinErr = 0;
std::string g_statusKey = "gs.status.signedout", g_statusExtra;

struct Lock {
	Lock() { EnterCriticalSection(&g_cs); }
	~Lock() { LeaveCriticalSection(&g_cs); }
};

void setStatus(const std::string& key, const std::string& extra = "") {
	Lock l;
	g_statusKey = key;
	g_statusExtra = extra;
}

void logLine(const std::string& line) {
	std::string f = g_cfgFile;
	size_t d = f.rfind('/');
	if (d == std::string::npos) return;
	FILE* fp = fopen((f.substr(0, d) + "/gamespace.log").c_str(), "ab");
	if (!fp) return;
	fprintf(fp, "%s\n", line.c_str());
	fclose(fp);
}

// ---------- persistence ----------
void saveSession() {
	std::string user, token, url; bool a, sh;
	{ Lock l; user = g_user; token = g_token; url = g_url; a = g_auto; sh = g_shots; }
	FILE* f = fopen(g_cfgFile.c_str(), "wb");
	if (!f) { logLine("SAVE FAILED: " + g_cfgFile); return; }
	fprintf(f, "user=%s\ntoken=%s\nauto=%d\nshots=%d\nurl=%s\n", user.c_str(), token.c_str(), a ? 1 : 0, sh ? 1 : 0, url.c_str());
	fclose(f);
}

void loadSession() {
	FILE* f = fopen(g_cfgFile.c_str(), "rb");
	if (!f) return;
	char line[512];
	while (fgets(line, sizeof(line), f)) {
		std::string s(line);
		while (!s.empty() && (s[s.size() - 1] == '\n' || s[s.size() - 1] == '\r')) s.erase(s.size() - 1);
		size_t eq = s.find('=');
		if (eq == std::string::npos) continue;
		std::string k = s.substr(0, eq), v = s.substr(eq + 1);
		Lock l;
		if (k == "user") g_user = v;
		else if (k == "token") g_token = v;
		else if (k == "auto") g_auto = (v == "1");
		else if (k == "shots") g_shots = (v == "1");
		else if (k == "url" && v.size() > 8) g_url = v;
	}
	fclose(f);
	if (!g_url.empty() && g_url[g_url.size() - 1] != '/') g_url += "/";
}

// ---------- helpers ----------
std::string urlEncode(const std::string& s) {
	static const char* hex = "0123456789ABCDEF";
	std::string o;
	for (size_t i = 0; i < s.size(); ++i) {
		unsigned char c = (unsigned char)s[i];
		if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' || c == '_' || c == '.')
			o += (char)c;
		else { o += '%'; o += hex[c >> 4]; o += hex[c & 15]; }
	}
	return o;
}

std::string urlDecode(const std::string& s) {
	std::string o;
	for (size_t i = 0; i < s.size(); ++i) {
		if (s[i] == '%' && i + 2 < s.size() + 0 && isxdigit((unsigned char)s[i + 1]) && isxdigit((unsigned char)s[i + 2])) {
			char h[3] = { s[i + 1], s[i + 2], 0 };
			o += (char)strtol(h, NULL, 16);
			i += 2;
		} else o += s[i];
	}
	return o;
}

std::string toStr(unsigned int v) { char b[32]; sprintf(b, "%u", v); return b; }

// File names on this PC are in the Windows ANSI code page (cp1251 for Russian); the server stores UTF-8.
std::string convertString(const std::string& in, UINT from, UINT to) {
	if (in.empty()) return in;
	int wn = MultiByteToWideChar(from, 0, in.data(), (int)in.size(), NULL, 0);
	if (wn <= 0) return in;
	std::wstring w((size_t)wn, L'\0');
	MultiByteToWideChar(from, 0, in.data(), (int)in.size(), &w[0], wn);
	int n = WideCharToMultiByte(to, 0, w.data(), wn, NULL, 0, NULL, NULL);
	if (n <= 0) return in;
	std::string out((size_t)n, '\0');
	WideCharToMultiByte(to, 0, w.data(), wn, &out[0], n, NULL, NULL);
	return out;
}
std::string acpToUtf8(const std::string& s) { return convertString(s, CP_ACP, CP_UTF8); }
std::string utf8ToAcp(const std::string& s) { return convertString(s, CP_UTF8, CP_ACP); }

// ---------- HTTP (WinINet) ----------
bool httpOnce(DWORD accessType, const std::string& url, const std::string* body, const char* contentType, std::string& out, std::string& err) {
	out.clear();
	char host[256] = {0}, path[2048] = {0}, extra[2048] = {0};
	URL_COMPONENTSA uc;
	memset(&uc, 0, sizeof(uc));
	uc.dwStructSize = sizeof(uc);
	uc.lpszHostName = host; uc.dwHostNameLength = sizeof(host);
	uc.lpszUrlPath = path; uc.dwUrlPathLength = sizeof(path);
	uc.lpszExtraInfo = extra; uc.dwExtraInfoLength = sizeof(extra);
	if (!InternetCrackUrlA(url.c_str(), 0, 0, &uc)) { err = "url"; return false; }

	HINTERNET net = InternetOpenA("Mozilla/5.0 (Windows NT 10.0; Win64; x64) GamespaceMCPE/1.0", accessType, NULL, NULL, 0);
	if (!net) { g_lastWinErr = GetLastError(); err = "net"; return false; }
	// make sure TLS 1.0-1.2 are enabled (old Windows versions have only SSL3/TLS1.0 by default)
	DWORD prot = 0x00000080 | 0x00000200 | 0x00000800;
	InternetSetOptionA(net, 77 /*INTERNET_OPTION_SECURE_PROTOCOLS*/, &prot, sizeof(prot));
	DWORD timeout = 30000;
	InternetSetOptionA(net, INTERNET_OPTION_CONNECT_TIMEOUT, &timeout, sizeof(timeout));
	InternetSetOptionA(net, INTERNET_OPTION_RECEIVE_TIMEOUT, &timeout, sizeof(timeout));
	InternetSetOptionA(net, INTERNET_OPTION_SEND_TIMEOUT, &timeout, sizeof(timeout));

	bool ok = false;
	HINTERNET conn = InternetConnectA(net, host, uc.nPort, NULL, NULL, INTERNET_SERVICE_HTTP, 0, 0);
	if (conn) {
		DWORD flags = INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_UI | INTERNET_FLAG_NO_COOKIES;
		if (uc.nScheme == INTERNET_SCHEME_HTTPS) flags |= INTERNET_FLAG_SECURE;
		std::string target = std::string(path) + extra;
		HINTERNET req = HttpOpenRequestA(conn, body ? "POST" : "GET", target.c_str(), NULL, NULL, NULL, flags, 0);
		if (req) {
			std::string hdr;
			if (body && contentType) hdr = std::string("Content-Type: ") + contentType + "\r\n";
			if (!gsCookie.empty()) hdr += "Cookie: __test=" + gsCookie + "\r\n";
			BOOL sent = HttpSendRequestA(req, hdr.empty() ? NULL : hdr.c_str(), (DWORD)hdr.size(),
				body ? (LPVOID)body->data() : NULL, body ? (DWORD)body->size() : 0);
			if (sent) {
				DWORD code = 0, len = sizeof(code);
				HttpQueryInfoA(req, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &code, &len, NULL);
				char buf[16384];
				DWORD got = 0;
				while (InternetReadFile(req, buf, sizeof(buf), &got) && got > 0) {
					out.append(buf, got);
					if (out.size() > 64u * 1024 * 1024) break;
				}
				if (code == 200) ok = true;
				else err = "http" + toStr(code);
			} else {
				DWORD e = GetLastError();
				g_lastWinErr = e;
				err = (e == ERROR_INTERNET_INVALID_CA || e == ERROR_INTERNET_SEC_CERT_DATE_INVALID ||
					e == ERROR_INTERNET_SEC_CERT_CN_INVALID || e == ERROR_INTERNET_SEC_CERT_ERRORS) ? "ssl" : "net";
			}
			InternetCloseHandle(req);
		} else { g_lastWinErr = GetLastError(); err = "net"; }
		InternetCloseHandle(conn);
	} else { g_lastWinErr = GetLastError(); err = "net"; }
	InternetCloseHandle(net);
	return ok;
}

// WinHTTP lives in GamespaceWinHttp.cpp (winhttp.h and wininet.h cannot be included together)

bool httpWin(const std::string& url, const std::string* body, const char* contentType, std::string& out, std::string& err) {
	unsigned long we = 0;
	bool ok = gsWinHttpRequest(url, body, contentType, out, err, we);
	if (!ok) g_lastWinErr = we;
	return ok;
}

// WinINet with system proxy, WinINet direct, then WinHTTP. Every attempt is written to gamespace.log
bool httpRequest(const std::string& url, const std::string* body, const char* contentType, std::string& out, std::string& err) {
	if (httpOnce(INTERNET_OPEN_TYPE_PRECONFIG, url, body, contentType, out, err)) return true;
	logLine("WinINet(proxy) " + url + " -> " + err + " " + toStr((unsigned int)g_lastWinErr));
	if (err == "net" || err == "ssl") {
		std::string e2;
		if (httpOnce(INTERNET_OPEN_TYPE_DIRECT, url, body, contentType, out, e2)) { err.clear(); return true; }
		logLine("WinINet(direct) " + url + " -> " + e2 + " " + toStr((unsigned int)g_lastWinErr));
		std::string e3;
		if (httpWin(url, body, contentType, out, e3)) { err.clear(); return true; }
		logLine("WinHTTP " + url + " -> " + e3 + " " + toStr((unsigned int)g_lastWinErr));
		err = e3;
		if (url.compare(0, 7, "http://") == 0) {
			std::string e4, diag;
			if (gsRawHttpRequest(url, body, contentType, out, e4, diag)) { logLine("RAW " + diag + " -> ok"); err.clear(); return true; }
			logLine("RAW " + url + " -> " + e4 + " / " + diag);
			if (e4.compare(0, 4, "http") == 0) err = e4;
		}
	}
	return false;
}

std::string fromHex(const std::string& h) {
	std::string o;
	for (size_t i = 0; i + 1 < h.size(); i += 2) o += (char)strtol(h.substr(i, 2).c_str(), NULL, 16);
	return o;
}

// The free host answers unknown clients with a tiny page: var a=toNumbers("key"),b=toNumbers("iv"),c=toNumbers("data");
// document.cookie = "__test=" + hex(AES-CBC-decrypt(c, a, b)). We do the same and send that cookie.
bool solveChallenge(const std::string& page, std::string& cookie) {
	std::string parts[3];
	size_t pos = 0;
	for (int i = 0; i < 3; ++i) {
		pos = page.find("toNumbers(\"", pos);
		if (pos == std::string::npos) return false;
		pos += 11;
		size_t end = page.find('"', pos);
		if (end == std::string::npos) return false;
		parts[i] = page.substr(pos, end - pos);
	}
	std::string plain;
	if (!gsaes::decryptCbc(fromHex(parts[0]), fromHex(parts[1]), fromHex(parts[2]), plain)) return false;
	static const char* hex = "0123456789abcdef";
	cookie.clear();
	for (size_t i = 0; i < plain.size(); ++i) { cookie += hex[((unsigned char)plain[i]) >> 4]; cookie += hex[((unsigned char)plain[i]) & 15]; }
	return true;
}

// httpRequest + automatic solving of the host's browser check (retry once with the cookie)
bool httpSolved(const std::string& url, const std::string* body, const char* contentType, std::string& out, std::string& err) {
	for (int i = 0; i < 2; ++i) {
		if (!httpRequest(url, body, contentType, out, err)) return false;
		if (out.find("GS1 ") != std::string::npos) return true;
		std::string c;
		if (i == 0 && solveChallenge(out, c)) { gsCookie = c; logLine("browser check solved"); continue; }
		break;
	}
	return true;
}

struct Reply {
	bool ok;            // transport ok and server said "GS1 OK"
	std::string err;    // error code (server code or "net", "ssl", "proto", "httpNNN")
	std::string head;   // text after "GS1 OK" on the first line
	std::string body;   // everything after the first line
};

Reply apiCall(const std::string& action, const std::string& query, const std::string* post, const char* ctype) {
	Reply r; r.ok = false;
	std::string url, token;
	{ Lock l; url = g_url; token = g_token; }
	url += "api.php?i=1&a=" + action;
	if (!token.empty()) url += "&t=" + urlEncode(token);
	url += query;
	std::string raw, err;
	if (!httpSolved(url, post, ctype, raw, err)) {
		// No (working) HTTPS on the host: fall back to plain http and remember it
		if ((err == "net" || err == "ssl") && url.compare(0, 8, "https://") == 0) {
			std::string plain = "http://" + url.substr(8), err2;
			if (httpSolved(plain, post, ctype, raw, err2)) {
				Lock l;
				g_url = "http://" + g_url.substr(8);
				saveSession();
				err.clear();
			}
		}
		if (!err.empty()) { r.err = err; return r; }
	}
	size_t p = raw.find("GS1 ");
	if (p == std::string::npos) {
		std::string head = raw.substr(0, 400);
		for (size_t i = 0; i < head.size(); ++i) if (head[i] == '\n' || head[i] == '\r') head[i] = ' ';
		logLine("BAD REPLY from " + url + " : " + head);
		r.err = "proto"; return r;
	}
	size_t nl = raw.find('\n', p);
	std::string first = raw.substr(p + 4, (nl == std::string::npos ? raw.size() : nl) - (p + 4));
	while (!first.empty() && (first[first.size() - 1] == '\r')) first.erase(first.size() - 1);
	if (nl != std::string::npos) r.body = raw.substr(nl + 1);
	if (first.compare(0, 2, "OK") == 0) {
		r.ok = true;
		r.head = first.size() > 3 ? first.substr(3) : "";
	} else if (first.compare(0, 3, "ERR") == 0) {
		r.err = first.size() > 4 ? first.substr(4) : "unknown";
		size_t sp = r.err.find(' ');
		if (sp != std::string::npos) r.err = r.err.substr(0, sp);
	} else r.err = "proto";
	return r;
}

std::string bodyValue(const std::string& body, const std::string& key) {
	size_t pos = 0;
	while (pos < body.size()) {
		size_t nl = body.find('\n', pos);
		if (nl == std::string::npos) nl = body.size();
		std::string line = body.substr(pos, nl - pos);
		while (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
		if (line.compare(0, key.size() + 1, key + "=") == 0) return line.substr(key.size() + 1);
		pos = nl + 1;
	}
	return "";
}

std::string errorText(const std::string& code) {
	std::string key = "gs.err." + code;
	std::string t = I18n::get(key);
	if (t == key || t.empty()) return I18n::get("gs.err.other") + " (" + code + ")";
	if (code == "net" || code == "ssl") t += " [" + toStr((unsigned int)g_lastWinErr) + "]";
	return t;
}

// ---------- worlds on disk ----------
struct LocalWorld { std::string id; unsigned int mtime; };

unsigned int fileTimeToUnix(const FILETIME& ft) {
	unsigned __int64 t = ((unsigned __int64)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
	if (t < 116444736000000000ULL) return 0;
	return (unsigned int)((t - 116444736000000000ULL) / 10000000ULL);
}

void unixToFileTime(unsigned int u, FILETIME& ft) {
	unsigned __int64 t = (unsigned __int64)u * 10000000ULL + 116444736000000000ULL;
	ft.dwLowDateTime = (DWORD)(t & 0xffffffff);
	ft.dwHighDateTime = (DWORD)(t >> 32);
}

struct FileEntry { std::string name; unsigned int mtime; };

void listFiles(const std::string& dir, std::vector<FileEntry>& out) {
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA((dir + "/*").c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE) return;
	do {
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
		FileEntry e; e.name = fd.cFileName; e.mtime = fileTimeToUnix(fd.ftLastWriteTime);
		out.push_back(e);
	} while (FindNextFileA(h, &fd));
	FindClose(h);
}

void listWorlds(const std::string& worldsDir, std::vector<LocalWorld>& out) {
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA((worldsDir + "/*").c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE) return;
	do {
		if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
		std::string id = fd.cFileName;
		if (id == "." || id == ".." || id.empty() || id[0] == '_') continue; // "_LastJoinedServer" etc.
		std::vector<FileEntry> files;
		listFiles(worldsDir + "/" + id, files);
		bool hasLevel = false; unsigned int m = 0;
		for (size_t i = 0; i < files.size(); ++i) {
			if (files[i].name == "level.dat") hasLevel = true;
			if (files[i].mtime > m) m = files[i].mtime;
		}
		if (!hasLevel) continue;
		LocalWorld w; w.id = id; w.mtime = m;
		out.push_back(w);
	} while (FindNextFileA(h, &fd));
	FindClose(h);
}

bool readFile(const std::string& path, std::string& out) {
	FILE* f = fopen(path.c_str(), "rb");
	if (!f) return false;
	fseek(f, 0, SEEK_END);
	long n = ftell(f);
	fseek(f, 0, SEEK_SET);
	out.resize(n > 0 ? (size_t)n : 0);
	if (n > 0 && fread(&out[0], 1, (size_t)n, f) != (size_t)n) { fclose(f); return false; }
	fclose(f);
	return true;
}

// ---------- container "GSW1" ----------
// "GSW1" | u32 fileCount | per file: u16 nameLen, name, u32 rawLen, u32 packedLen, packed
// packed = zero run-length coding: a 0 byte is followed by the run length (1..255)
void put32(std::string& s, unsigned int v) { for (int i = 0; i < 4; ++i) s += (char)((v >> (8 * i)) & 255); }
void put16(std::string& s, unsigned int v) { s += (char)(v & 255); s += (char)((v >> 8) & 255); }
unsigned int get32(const unsigned char* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned int)p[3] << 24); }

void rleEncode(const std::string& in, std::string& out) {
	size_t i = 0;
	while (i < in.size()) {
		if (in[i] == 0) {
			size_t run = 1;
			while (i + run < in.size() && in[i + run] == 0 && run < 255) ++run;
			out += (char)0; out += (char)run;
			i += run;
		} else out += in[i++];
	}
}

bool rleDecode(const unsigned char* p, size_t n, size_t rawLen, std::string& out) {
	out.clear();
	out.reserve(rawLen);
	size_t i = 0;
	while (i < n) {
		if (p[i] == 0) {
			if (i + 1 >= n) return false;
			out.append((size_t)p[i + 1], (char)0);
			i += 2;
		} else out += (char)p[i++];
		if (out.size() > rawLen) return false;
	}
	return out.size() == rawLen;
}

bool packWorld(const std::string& dir, std::string& blob) {
	std::vector<FileEntry> files;
	listFiles(dir, files);
	blob = "GSW1";
	put32(blob, (unsigned int)files.size());
	for (size_t i = 0; i < files.size(); ++i) {
		std::string raw, packed;
		if (!readFile(dir + "/" + files[i].name, raw)) return false;
		rleEncode(raw, packed);
		put16(blob, (unsigned int)files[i].name.size());
		blob += files[i].name;
		put32(blob, (unsigned int)raw.size());
		put32(blob, (unsigned int)packed.size());
		blob += packed;
		if (blob.size() > MAX_BLOB) return true; // caller checks the size
	}
	return true;
}

bool safeName(const std::string& n) {
	if (n.empty() || n.size() > 100 || n == "." || n == "..") return false;
	for (size_t i = 0; i < n.size(); ++i) {
		char c = n[i];
		if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' || (unsigned char)c < 32) return false;
	}
	return true;
}

bool unpackWorld(const std::string& blob, const std::string& dir, unsigned int mtime) {
	const unsigned char* p = (const unsigned char*)blob.data();
	size_t n = blob.size();
	if (n < 8 || memcmp(p, "GSW1", 4) != 0) return false;
	unsigned int count = get32(p + 4);
	if (count > 64) return false;
	struct Out { std::string name, data; };
	std::vector<Out> outs;
	size_t pos = 8;
	for (unsigned int i = 0; i < count; ++i) {
		if (pos + 2 > n) return false;
		unsigned int nl = p[pos] | (p[pos + 1] << 8); pos += 2;
		if (pos + nl + 8 > n) return false;
		Out o; o.name.assign((const char*)p + pos, nl); pos += nl;
		unsigned int rawLen = get32(p + pos), packedLen = get32(p + pos + 4); pos += 8;
		if (pos + packedLen > n || rawLen > 256u * 1024 * 1024 || !safeName(o.name)) return false;
		if (!rleDecode(p + pos, packedLen, rawLen, o.data)) return false;
		pos += packedLen;
		outs.push_back(o);
	}
	CreateDirectoryA(dir.c_str(), NULL);
	// write everything to temporary names first, then swap in
	for (size_t i = 0; i < outs.size(); ++i) {
		FILE* f = fopen((dir + "/" + outs[i].name + ".gs_tmp").c_str(), "wb");
		if (!f) return false;
		bool ok = outs[i].data.empty() || fwrite(outs[i].data.data(), 1, outs[i].data.size(), f) == outs[i].data.size();
		fclose(f);
		if (!ok) return false;
	}
	for (size_t i = 0; i < outs.size(); ++i) {
		std::string dst = dir + "/" + outs[i].name;
		if (!MoveFileExA((dst + ".gs_tmp").c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING)) return false;
		HANDLE h = CreateFileA(dst.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
		if (h != INVALID_HANDLE_VALUE) {
			FILETIME ft; unixToFileTime(mtime, ft);
			SetFileTime(h, NULL, NULL, &ft);
			CloseHandle(h);
		}
	}
	return true;
}

// ---------- library worlds (published on the site, added to the user's library there) ----------
// gamespace_lib.txt remembers which library world went into which folder, so "download" never makes copies
std::string libMapFile() {
	std::string f = g_cfgFile;
	size_t p = f.rfind("gamespace.txt");
	return p == std::string::npos ? f + ".lib" : f.substr(0, p) + "gamespace_lib.txt";
}
void loadLibMap(std::vector<std::pair<std::string, std::string> >& m) {
	std::string s;
	if (!readFile(libMapFile(), s)) return;
	size_t pos = 0;
	while (pos < s.size()) {
		size_t nl = s.find('\n', pos);
		if (nl == std::string::npos) nl = s.size();
		std::string line = s.substr(pos, nl - pos);
		pos = nl + 1;
		while (!line.empty() && (line[line.size() - 1] == '\r')) line.erase(line.size() - 1);
		size_t t = line.find('\t');
		if (t != std::string::npos && t > 0) m.push_back(std::make_pair(line.substr(0, t), line.substr(t + 1)));
	}
}
void saveLibMap(const std::vector<std::pair<std::string, std::string> >& m) {
	std::string s;
	for (size_t i = 0; i < m.size(); ++i) s += m[i].first + "\t" + m[i].second + "\n";
	FILE* f = fopen(libMapFile().c_str(), "wb");
	if (!f) return;
	fwrite(s.data(), 1, s.size(), f);
	fclose(f);
}
bool dirExists(const std::string& path) {
	DWORD a = GetFileAttributesA(path.c_str());
	return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
// a free folder name for a downloaded library world, made from its title
std::string libFolderName(const std::string& worldsDir, const std::string& title) {
	std::string n;
	for (size_t i = 0; i < title.size() && n.size() < 50; ++i) {
		char c = title[i];
		if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' || (unsigned char)c < 32) c = '_';
		n += c;
	}
	while (!n.empty() && (n[0] == '_' || n[0] == ' ' || n[0] == '.')) n.erase(0, 1);
	while (!n.empty() && (n[n.size() - 1] == ' ' || n[n.size() - 1] == '.')) n.erase(n.size() - 1);
	if (n.empty()) n = "World";
	std::string name = n;
	for (int k = 2; dirExists(worldsDir + "/" + name) && k < 100; ++k) name = n + " (" + toStr((unsigned int)k) + ")";
	return name;
}

// ---------- operations ----------
struct RemoteWorld { std::string id; unsigned int mtime, size; };

// action "list" (worlds, rows "W") or "slist" (screenshots, rows "S")
bool fetchList(const std::string& action, std::vector<RemoteWorld>& out, std::string& err) {
	Reply r = apiCall(action, "", NULL, NULL);
	if (!r.ok) { err = r.err; return false; }
	const std::string prefix = action == "list" ? "W\t" : "S\t";
	size_t pos = 0;
	while (pos < r.body.size()) {
		size_t nl = r.body.find('\n', pos);
		if (nl == std::string::npos) nl = r.body.size();
		std::string line = r.body.substr(pos, nl - pos);
		pos = nl + 1;
		if (line.compare(0, 2, prefix) != 0) continue;
		size_t a = line.find('\t', 2), b = a == std::string::npos ? a : line.find('\t', a + 1);
		if (a == std::string::npos || b == std::string::npos) continue;
		RemoteWorld w;
		w.id = utf8ToAcp(urlDecode(line.substr(2, a - 2)));
		w.mtime = (unsigned int)strtoul(line.substr(a + 1, b - a - 1).c_str(), NULL, 10);
		w.size = (unsigned int)strtoul(line.substr(b + 1).c_str(), NULL, 10);
		out.push_back(w);
	}
	return true;
}

// Downloads a binary reply ("GS1 OK <len>\n" + data). Returns "" or an error code.
std::string fetchBlob(const std::string& action, const std::string& id, std::string& blob) {
	std::string raw, err;
	std::string url, token;
	{ Lock l; url = g_url; token = g_token; }
	url += "api.php?i=1&a=" + action + "&t=" + urlEncode(token) + "&w=" + urlEncode(acpToUtf8(id));
	if (!httpSolved(url, NULL, NULL, raw, err)) return err;
	size_t p = raw.find("GS1 ");
	if (p == std::string::npos) return "proto";
	size_t nl = raw.find('\n', p);
	if (nl == std::string::npos) return "proto";
	std::string first = raw.substr(p + 4, nl - p - 4);
	if (first.compare(0, 2, "OK") != 0) {
		std::string e = first.size() > 4 ? first.substr(4) : "unknown";
		size_t sp = e.find(' '); if (sp != std::string::npos) e = e.substr(0, sp);
		while (!e.empty() && (e[e.size() - 1] == '\r')) e.erase(e.size() - 1);
		return e;
	}
	unsigned int len = (unsigned int)strtoul(first.size() > 3 ? first.c_str() + 3 : "0", NULL, 10);
	if (nl + 1 + len > raw.size()) return "proto";
	blob = raw.substr(nl + 1, len);
	return "";
}

std::string logged(const std::string& what, const std::string& id, const std::string& result) {
	logLine(what + " '" + id + "' -> " + (result.empty() ? "OK" : result));
	return result;
}

// returns "" on success, otherwise an error code
std::string uploadWorld(const std::string& worldsDir, const LocalWorld& w) {
	std::string blob;
	if (!packWorld(worldsDir + "/" + w.id, blob)) return logged("UPLOAD world", w.id, "io");
	if (blob.size() > MAX_BLOB) return logged("UPLOAD world", w.id, "too_big");
	Reply r = apiCall("put", "&w=" + urlEncode(acpToUtf8(w.id)) + "&m=" + toStr(w.mtime), &blob, "application/octet-stream");
	return logged("UPLOAD world", w.id, r.ok ? "" : r.err);
}

std::string downloadWorld(const std::string& worldsDir, const RemoteWorld& w) {
	if (!safeName(w.id)) return logged("DOWNLOAD world", w.id, "bad_data");
	std::string blob;
	std::string e = fetchBlob("get", w.id, blob);
	if (e.empty() && !unpackWorld(blob, worldsDir + "/" + w.id, w.mtime)) e = "bad_data";
	return logged("DOWNLOAD world", w.id, e);
}

// ---- screenshots (folder ./screenshots) ----
bool isImageName(const std::string& n) {
	std::string l = n;
	for (size_t i = 0; i < l.size(); ++i) l[i] = (char)tolower((unsigned char)l[i]);
	size_t d = l.rfind('.');
	if (d == std::string::npos) return false;
	std::string ext = l.substr(d);
	return ext == ".png" || ext == ".jpg" || ext == ".jpeg";
}

void listShots(const std::string& dir, std::vector<FileEntry>& out) {
	std::vector<FileEntry> all;
	listFiles(dir, all);
	for (size_t i = 0; i < all.size(); ++i) if (isImageName(all[i].name)) out.push_back(all[i]);
}

std::string uploadShot(const std::string& dir, const FileEntry& f) {
	std::string data;
	if (!readFile(dir + "/" + f.name, data)) return logged("UPLOAD shot", f.name, "io");
	if (data.size() > 600u * 1024) { // old screenshots are stored uncompressed: shrink them for the upload (the file on disk stays as it is)
		std::string shrunk; // 'small' is a macro in rpcndr.h
		if (pngutil::recompress(data, shrunk) && shrunk.size() < data.size()) data.swap(shrunk);
	}
	if (data.size() > MAX_SHOT) return logged("UPLOAD shot", f.name, "too_big");
	Reply r = apiCall("sput", "&w=" + urlEncode(acpToUtf8(f.name)) + "&m=" + toStr(f.mtime), &data, "application/octet-stream");
	return logged("UPLOAD shot", f.name, r.ok ? "" : r.err);
}

std::string downloadShot(const std::string& dir, const RemoteWorld& w) {
	if (!safeName(w.id) || !isImageName(w.id)) return logged("DOWNLOAD shot", w.id, "bad_data");
	std::string blob;
	std::string e = fetchBlob("sget", w.id, blob);
	if (e.empty()) {
		CreateDirectoryA(dir.c_str(), NULL);
		std::string dst = dir + "/" + w.id;
		FILE* f = fopen(dst.c_str(), "wb");
		if (!f) e = "io";
		else {
			bool ok = fwrite(blob.data(), 1, blob.size(), f) == blob.size();
			fclose(f);
			if (!ok) e = "io";
			else {
				HANDLE h = CreateFileA(dst.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
				if (h != INVALID_HANDLE_VALUE) { FILETIME ft; unixToFileTime(w.mtime, ft); SetFileTime(h, NULL, NULL, &ft); CloseHandle(h); }
			}
		}
	}
	return logged("DOWNLOAD shot", w.id, e);
}

void authFailed() { Lock l; g_token.clear(); g_user.clear(); saveSession(); setStatus("gs.status.expired"); }

void runSync(const Task& t, bool doUp, bool doDown, bool force) {
	setStatus("gs.status.working");
	std::vector<RemoteWorld> remote; std::string err;
	if (!fetchList("list", remote, err)) {
		if (err == "auth") authFailed();
		else setStatus("gs.status.error", errorText(err));
		return;
	}
	{
		// statistics: absolute totals, the server keeps the maximum per field (old servers just refuse)
		std::string body = Stats::toQuery() + "&playing=0&ach=" + Achievements::ids();
		apiCall("statput", "", &body, "application/x-www-form-urlencoded");
	}
	std::vector<LocalWorld> local;
	listWorlds(t.worldsDir, local);
	int up = 0, down = 0, failed = 0, skippedOpen = 0;
	std::string lastErr;

	for (size_t i = 0; i < local.size(); ++i) {
		const RemoteWorld* rw = NULL;
		for (size_t j = 0; j < remote.size(); ++j) if (remote[j].id == local[i].id) rw = &remote[j];
		bool upload = false;
		if (doUp) upload = force || !rw || local[i].mtime > rw->mtime + 2;
		if (!upload) continue;
		setStatus("gs.status.uploading", local[i].id);
		std::string e = uploadWorld(t.worldsDir, local[i]);
		if (e.empty()) ++up; else { ++failed; lastErr = e; }
	}
	for (size_t j = 0; j < remote.size(); ++j) {
		const LocalWorld* lw = NULL;
		for (size_t i = 0; i < local.size(); ++i) if (local[i].id == remote[j].id) lw = &local[i];
		bool download = false;
		if (doDown) download = force || !lw || remote[j].mtime > lw->mtime + 2;
		if (!download) continue;
		if (lw && !force && lw->mtime > remote[j].mtime) continue;
		if (t.levelOpen) { ++skippedOpen; continue; } // never overwrite a world while playing
		setStatus("gs.status.downloading", remote[j].id);
		std::string e = downloadWorld(t.worldsDir, remote[j]);
		if (e.empty()) ++down; else { ++failed; lastErr = e; }
	}

	if (t.shots) {
		// screenshots never change after they are taken: copy the ones the other side does not have yet
		std::vector<RemoteWorld> rs; std::vector<FileEntry> ls;
		std::string e2;
		if (fetchList("slist", rs, e2)) {
			listShots(t.shotsDir, ls);
			if (doUp) for (size_t i = 0; i < ls.size(); ++i) {
				bool has = false;
				for (size_t j = 0; j < rs.size(); ++j) if (rs[j].id == ls[i].name) has = true;
				if (has && !force) continue;
				setStatus("gs.status.uploading", ls[i].name);
				std::string e = uploadShot(t.shotsDir, ls[i]);
				if (e.empty()) ++up; else { ++failed; lastErr = e; }
			}
			if (doDown) for (size_t j = 0; j < rs.size(); ++j) {
				bool has = false;
				for (size_t i = 0; i < ls.size(); ++i) if (ls[i].name == rs[j].id) has = true;
				if (has && !force) continue;
				setStatus("gs.status.downloading", rs[j].id);
				std::string e = downloadShot(t.shotsDir, rs[j]);
				if (e.empty()) ++down; else { ++failed; lastErr = e; }
			}
		} else { ++failed; lastErr = e2; }
	}
	std::string summary = "^" + toStr(up) + " v" + toStr(down);
	if (failed) setStatus("gs.status.partial", summary + " / " + errorText(lastErr));
	else if (skippedOpen) setStatus("gs.status.skipped", summary);
	else setStatus("gs.status.done", summary);
}

void runRefresh(const Task& t) {
	if (!t.quiet) setStatus("gs.status.working");
	std::vector<RemoteWorld> rw, rs; std::string err;
	if (!fetchList("list", rw, err)) { if (err == "auth") authFailed(); else setStatus("gs.status.error", errorText(err)); return; }
	fetchList("slist", rs, err); // old servers without screenshots just give an empty list
	std::vector<LocalWorld> lw; listWorlds(t.worldsDir, lw);
	std::vector<FileEntry> ls; listShots(t.shotsDir, ls);

	std::vector<GsItem> items;
	for (size_t i = 0; i < lw.size(); ++i) {
		GsItem it; it.kind = 0; it.id = lw[i].id; it.local = true; it.remote = false; it.lmtime = lw[i].mtime; it.rmtime = 0; it.size = 0;
		items.push_back(it);
	}
	for (size_t j = 0; j < rw.size(); ++j) {
		bool found = false;
		for (size_t i = 0; i < items.size(); ++i) if (items[i].kind == 0 && items[i].id == rw[j].id) { items[i].remote = true; items[i].rmtime = rw[j].mtime; items[i].size = rw[j].size; found = true; }
		if (!found) { GsItem it; it.kind = 0; it.id = rw[j].id; it.local = false; it.remote = true; it.lmtime = 0; it.rmtime = rw[j].mtime; it.size = rw[j].size; items.push_back(it); }
	}
	for (size_t i = 0; i < ls.size(); ++i) {
		GsItem it; it.kind = 1; it.id = ls[i].name; it.local = true; it.remote = false; it.lmtime = ls[i].mtime; it.rmtime = 0; it.size = 0;
		items.push_back(it);
	}
	for (size_t j = 0; j < rs.size(); ++j) {
		bool found = false;
		for (size_t i = 0; i < items.size(); ++i) if (items[i].kind == 1 && items[i].id == rs[j].id) { items[i].remote = true; items[i].rmtime = rs[j].mtime; found = true; }
		if (!found) { GsItem it; it.kind = 1; it.id = rs[j].id; it.local = false; it.remote = true; it.lmtime = 0; it.rmtime = rs[j].mtime; it.size = rs[j].size; items.push_back(it); }
	}
	// worlds from the web library (old servers do not know "liblist": just no items)
	{
		Reply lr = apiCall("liblist", "", NULL, NULL);
		if (lr.ok) {
			std::vector<std::pair<std::string, std::string> > map; loadLibMap(map);
			size_t pos = 0;
			while (pos < lr.body.size()) {
				size_t nl = lr.body.find('\n', pos);
				if (nl == std::string::npos) nl = lr.body.size();
				std::string line = lr.body.substr(pos, nl - pos);
				pos = nl + 1;
				while (!line.empty() && (line[line.size() - 1] == '\r')) line.erase(line.size() - 1);
				if (line.compare(0, 2, "L\t") != 0) continue;
				std::vector<std::string> f; size_t a = 2;
				for (;;) { size_t b = line.find('\t', a); if (b == std::string::npos) { f.push_back(line.substr(a)); break; } f.push_back(line.substr(a, b - a)); a = b + 1; }
				if (f.size() < 5) continue;
				GsItem it; it.kind = 2; it.id = f[0];
				it.title = utf8ToAcp(urlDecode(f[1])); it.author = utf8ToAcp(urlDecode(f[2]));
				it.rmtime = (unsigned int)strtoul(f[3].c_str(), NULL, 10); it.size = (unsigned int)strtoul(f[4].c_str(), NULL, 10);
				it.remote = true; it.local = false; it.lmtime = 0;
				for (size_t m = 0; m < map.size(); ++m) if (map[m].first == it.id && dirExists(t.worldsDir + "/" + map[m].second)) { it.local = true; it.lmtime = it.rmtime; }
				items.push_back(it);
			}
		}
	}
	{ Lock l; g_items = items; g_itemsReady = true; }
	if (!t.quiet) setStatus("gs.status.listed");
}

void runTransfer(const Task& t) {
	int ok = 0, failed = 0, skippedOpen = 0;
	std::string lastErr;
	for (size_t i = 0; i < t.sel.size(); ++i) {
		const GsItem& it = t.sel[i];
		std::string e;
		setStatus(t.selUp ? "gs.status.uploading" : "gs.status.downloading", it.id);
		if (t.selUp) {
			if (!it.local) continue;
			if (it.kind == 0) { LocalWorld w; w.id = it.id; w.mtime = it.lmtime; e = uploadWorld(t.worldsDir, w); }
			else { FileEntry f; f.name = it.id; f.mtime = it.lmtime; e = uploadShot(t.shotsDir, f); }
		} else {
			if (!it.remote) continue;
			if (it.kind == 2) {
				if (it.local) continue; // already downloaded
				std::string blob;
				e = fetchBlob("libget", it.id, blob);
				if (e.empty()) {
					std::string folder = libFolderName(t.worldsDir, it.title);
					if (!unpackWorld(blob, t.worldsDir + "/" + folder, it.rmtime)) e = "bad_data";
					else { std::vector<std::pair<std::string, std::string> > map; loadLibMap(map); map.push_back(std::make_pair(it.id, folder)); saveLibMap(map); }
				}
				logged("DOWNLOAD library", it.title, e);
				if (e.empty()) ++ok; else { ++failed; lastErr = e; if (e == "auth") { authFailed(); return; } }
				continue;
			}
			RemoteWorld w; w.id = it.id; w.mtime = it.rmtime; w.size = it.size;
			if (it.kind == 0) { if (t.levelOpen) { ++skippedOpen; continue; } e = downloadWorld(t.worldsDir, w); }
			else e = downloadShot(t.shotsDir, w);
		}
		if (e.empty()) ++ok; else { ++failed; lastErr = e; if (e == "auth") { authFailed(); return; } }
	}
	std::string summary = toStr(ok) + " OK";
	if (failed) setStatus("gs.status.partial", summary + " / " + errorText(lastErr));
	else if (skippedOpen) setStatus("gs.status.skipped", summary);
	else setStatus("gs.status.done", summary);
}

void doLoginLike(const Task& t) {
	setStatus("gs.status.working");
	std::string body = "user=" + urlEncode(t.user) + "&pass=" + urlEncode(t.pass);
	Reply r = apiCall(t.op == OP_REGISTER ? "register" : "login", "", &body, "application/x-www-form-urlencoded");
	if (!r.ok) { setStatus("gs.status.error", errorText(r.err)); return; }
	std::string token = bodyValue(r.body, "token"), name = bodyValue(r.body, "user");
	if (token.empty()) { setStatus("gs.status.error", errorText("proto")); return; }
	{ Lock l; g_token = token; g_user = name.empty() ? t.user : name; }
	saveSession();
	setStatus("gs.status.signedin");
}

DWORD WINAPI threadProc(LPVOID p) {
	Task* t = (Task*)p;
	Task task = *t;
	delete t;
	for (;;) {
		switch (task.op) {
			case OP_LOGIN:
			case OP_REGISTER: doLoginLike(task); break;
			case OP_SYNC: runSync(task, true, true, false); break;
			case OP_UPLOAD: runSync(task, true, false, true); break;
			case OP_DOWNLOAD: runSync(task, false, true, true); break;
			case OP_REFRESH: runRefresh(task); break;
			case OP_TRANSFER: runTransfer(task); break;
			case OP_PING: { std::string b = std::string("playing=") + (task.playing ? "1" : "0"); apiCall("ping", "", &b, "application/x-www-form-urlencoded"); break; }
			default: break;
		}
		Lock l;
		if (g_rerun) { g_rerun = false; task.op = OP_SYNC; continue; }
		g_busy = false;
		break;
	}
	return 0;
}

bool startTask(Task* t, bool queueIfBusy) {
	{
		Lock l;
		if (g_busy) {
			if (queueIfBusy) g_rerun = true;
			delete t;
			return false;
		}
		g_busy = true;
	}
	if (g_thread) { CloseHandle(g_thread); g_thread = NULL; }
	g_thread = CreateThread(NULL, 0, threadProc, t, 0, NULL);
	if (!g_thread) { Lock l; g_busy = false; delete t; return false; }
	return true;
}

Task* newTask(Op op, Minecraft* mc) {
	Task* t = new Task();
	t->op = op;
	{ Lock l; t->worldsDir = g_worldsDir; t->shotsDir = g_root + "/screenshots"; t->shots = g_shots; }
	t->selUp = true; t->quiet = false; t->playing = false;
	t->levelOpen = mc && mc->level != NULL;
	return t;
}

} // namespace

Gamespace& Gamespace::get() { static Gamespace g; return g; }

void Gamespace::init(Minecraft* mc) {
	if (!g_csInit) { InitializeCriticalSection(&g_cs); g_csInit = true; }
	std::string root = mc->externalStoragePath.empty() ? "." : mc->externalStoragePath;
	g_root = root;
	g_worldsDir = root + "/games/com.mojang/minecraftWorlds";
	g_cfgFile = root + "/games/com.mojang/gamespace.txt";
	CreateDirectoryA((root + "/games").c_str(), NULL);
	CreateDirectoryA((root + "/games/com.mojang").c_str(), NULL);
	loadSession();
	if (loggedIn()) setStatus("gs.status.signedin");
	{
		// diagnostics: where are we running and which files exist
		char cwd[MAX_PATH] = {0};
		GetCurrentDirectoryA(MAX_PATH, cwd);
		WIN32_FILE_ATTRIBUTE_DATA a1, a2;
		bool h1 = GetFileAttributesExA(g_cfgFile.c_str(), GetFileExInfoStandard, &a1) != 0;
		bool h2 = GetFileAttributesExA("options.txt", GetFileExInfoStandard, &a2) != 0;
		logLine(std::string("START cwd=") + cwd + " session-file=" + (h1 ? toStr(a1.nFileSizeLow) + "B" : "none") +
			" options.txt=" + (h2 ? toStr(a2.nFileSizeLow) + "B" : "none") + " token=" + (loggedIn() ? "yes" : "no"));
	}
}

void Gamespace::shutdown() {
	if (!g_csInit) return;
	if (g_thread) {
		WaitForSingleObject(g_thread, 8000);
		CloseHandle(g_thread);
		g_thread = NULL;
	}
}

bool Gamespace::loggedIn() { if (!g_csInit) return false; Lock l; return !g_token.empty(); }
std::string Gamespace::user() { if (!g_csInit) return ""; Lock l; return g_user; }
bool Gamespace::autoSync() { if (!g_csInit) return false; Lock l; return g_auto; }
void Gamespace::setAutoSync(bool on) { if (!g_csInit) return; { Lock l; g_auto = on; } saveSession(); }
bool Gamespace::busy() { if (!g_csInit) return false; Lock l; return g_busy; }

std::string Gamespace::statusText() {
	if (!g_csInit) return "";
	std::string key, extra, user;
	{ Lock l; key = g_statusKey; extra = g_statusExtra; user = g_user; }
	std::string t = I18n::get(key);
	if (key == "gs.status.signedin") return t + " " + user;
	if (!extra.empty()) t += " " + extra;
	return t;
}

void Gamespace::login(const std::string& u, const std::string& p) {
	if (!g_csInit) return;
	Task* t = newTask(OP_LOGIN, NULL); t->user = u; t->pass = p;
	startTask(t, false);
}

void Gamespace::registerAccount(const std::string& u, const std::string& p) {
	if (!g_csInit) return;
	Task* t = newTask(OP_REGISTER, NULL); t->user = u; t->pass = p;
	startTask(t, false);
}

void Gamespace::logout() {
	if (!g_csInit) return;
	// tell the server to forget the token (best effort, in the background thread is overkill here)
	{ Lock l; g_token.clear(); g_user.clear(); }
	saveSession();
	setStatus("gs.status.signedout");
}

bool Gamespace::includeShots() { if (!g_csInit) return false; Lock l; return g_shots; }
void Gamespace::setIncludeShots(bool on) { if (!g_csInit) return; { Lock l; g_shots = on; } saveSession(); }
void Gamespace::refreshItems(Minecraft* mc, bool quiet) {
	if (!g_csInit || !loggedIn()) return;
	{ Lock l; g_itemsReady = false; g_items.clear(); }
	Task* t = newTask(OP_REFRESH, mc); t->quiet = quiet;
	startTask(t, false);
}
bool Gamespace::itemsReady() { if (!g_csInit) return false; Lock l; return g_itemsReady; }
std::vector<GsItem> Gamespace::items() { std::vector<GsItem> v; if (!g_csInit) return v; Lock l; return g_items; }
void Gamespace::transfer(Minecraft* mc, const std::vector<GsItem>& sel, bool upload) {
	if (!g_csInit || !loggedIn() || sel.empty()) return;
	Task* t = newTask(OP_TRANSFER, mc);
	t->sel = sel; t->selUp = upload;
	startTask(t, false);
}

void Gamespace::syncNow(Minecraft* mc) { if (g_csInit && loggedIn()) startTask(newTask(OP_SYNC, mc), false); }
void Gamespace::uploadAll(Minecraft* mc) { if (g_csInit && loggedIn()) startTask(newTask(OP_UPLOAD, mc), false); }
void Gamespace::downloadAll(Minecraft* mc) { if (g_csInit && loggedIn()) startTask(newTask(OP_DOWNLOAD, mc), false); }

void Gamespace::onGameStart(Minecraft* mc) {
	if (!g_csInit || !loggedIn()) return;
	if (autoSync()) startTask(newTask(OP_SYNC, mc), true);
	else startTask(newTask(OP_PING, mc), false); // "last seen" even without auto-sync
}
void Gamespace::onLeaveGame(Minecraft* mc) {
	if (!g_csInit || !loggedIn()) return;
	if (autoSync()) startTask(newTask(OP_SYNC, mc), true);
	else startTask(newTask(OP_PING, mc), true); // playing=0
}
// every minute while a world is open: "currently playing"
void Gamespace::heartbeat(Minecraft* mc) {
	if (!g_csInit || !loggedIn()) return;
	Task* t = newTask(OP_PING, mc); t->playing = true;
	startTask(t, false);
}

#else // ---- other platforms: the feature is not available ----

Gamespace& Gamespace::get() { static Gamespace g; return g; }
bool Gamespace::includeShots() { return false; }
void Gamespace::setIncludeShots(bool) {}
void Gamespace::refreshItems(Minecraft*, bool) {}
bool Gamespace::itemsReady() { return false; }
std::vector<GsItem> Gamespace::items() { return std::vector<GsItem>(); }
void Gamespace::transfer(Minecraft*, const std::vector<GsItem>&, bool) {}
void Gamespace::init(Minecraft*) {}
void Gamespace::shutdown() {}
bool Gamespace::loggedIn() { return false; }
std::string Gamespace::user() { return ""; }
bool Gamespace::autoSync() { return false; }
void Gamespace::setAutoSync(bool) {}
bool Gamespace::busy() { return false; }
std::string Gamespace::statusText() { return ""; }
void Gamespace::login(const std::string&, const std::string&) {}
void Gamespace::registerAccount(const std::string&, const std::string&) {}
void Gamespace::logout() {}
void Gamespace::syncNow(Minecraft*) {}
void Gamespace::uploadAll(Minecraft*) {}
void Gamespace::downloadAll(Minecraft*) {}
void Gamespace::onGameStart(Minecraft*) {}
void Gamespace::onLeaveGame(Minecraft*) {}
void Gamespace::heartbeat(Minecraft*) {}

#endif
