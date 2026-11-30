// Second HTTP stack (WinHTTP) - used by Gamespace.cpp when WinINet cannot connect
#ifdef WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <winhttp.h>
#include <string>
#include <vector>
#include <cstdio>
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "ws2_32.lib")

extern std::string gsCookie;

static std::string toStr(unsigned int v) { char b[32]; sprintf(b, "%u", v); return b; }

static std::wstring widen(const std::string& s) { return std::wstring(s.begin(), s.end()); }

bool gsWinHttpRequest(const std::string& url, const std::string* body, const char* contentType, std::string& out, std::string& err, unsigned long& winErr) {
	out.clear();
	std::wstring wurl = widen(url);
	wchar_t host[256] = {0}, path[2048] = {0}, extra[2048] = {0};
	URL_COMPONENTS uc;
	memset(&uc, 0, sizeof(uc));
	uc.dwStructSize = sizeof(uc);
	uc.lpszHostName = host; uc.dwHostNameLength = 256;
	uc.lpszUrlPath = path; uc.dwUrlPathLength = 2048;
	uc.lpszExtraInfo = extra; uc.dwExtraInfoLength = 2048;
	if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &uc)) { winErr = GetLastError(); err = "net"; return false; }
	HINTERNET ses = WinHttpOpen(L"Mozilla/5.0 GamespaceMCPE/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (!ses) { winErr = GetLastError(); err = "net"; return false; }
	WinHttpSetTimeouts(ses, 15000, 15000, 30000, 30000);
	bool ok = false;
	HINTERNET con = WinHttpConnect(ses, host, uc.nPort, 0);
	if (con) {
		std::wstring target = std::wstring(path) + extra;
		DWORD flags = uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0;
		HINTERNET req = WinHttpOpenRequest(con, body ? L"POST" : L"GET", target.c_str(), NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
		if (req) {
			std::wstring hdr = contentType && body ? L"Content-Type: " + widen(contentType) + L"\r\n" : L"";
			if (!gsCookie.empty()) hdr += L"Cookie: __test=" + widen(gsCookie) + L"\r\n";
			BOOL sent = WinHttpSendRequest(req, hdr.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : hdr.c_str(), (DWORD)hdr.size(),
				body ? (LPVOID)body->data() : WINHTTP_NO_REQUEST_DATA, body ? (DWORD)body->size() : 0, body ? (DWORD)body->size() : 0, 0);
			if (sent && WinHttpReceiveResponse(req, NULL)) {
				DWORD code = 0, len = sizeof(code);
				WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &code, &len, NULL);
				char buf[16384]; DWORD got = 0;
				while (WinHttpReadData(req, buf, sizeof(buf), &got) && got > 0) {
					out.append(buf, got);
					if (out.size() > 64u * 1024 * 1024) break;
				}
				if (code == 200) ok = true; else err = std::string("http") + toStr(code);
			} else { winErr = GetLastError(); err = "net"; }
			WinHttpCloseHandle(req);
		} else { winErr = GetLastError(); err = "net"; }
		WinHttpCloseHandle(con);
	} else { winErr = GetLastError(); err = "net"; }
	WinHttpCloseHandle(ses);
	return ok;
}


// Third stack: plain HTTP over a raw IPv4 socket (no proxy/IPv6/system HTTP stack involved).
// diag receives the DNS result and every connect error (written to gamespace.log by the caller).
bool gsRawHttpRequest(const std::string& url, const std::string* body, const char* contentType, std::string& out, std::string& err, std::string& diag) {
	out.clear();
	if (url.compare(0, 7, "http://") != 0) { err = "net"; diag = "raw: not http"; return false; }
	std::string rest = url.substr(7), hostport, path = "/";
	size_t sl = rest.find('/');
	if (sl == std::string::npos) hostport = rest; else { hostport = rest.substr(0, sl); path = rest.substr(sl); }
	std::string host = hostport, port = "80";
	size_t col = hostport.find(':');
	if (col != std::string::npos) { host = hostport.substr(0, col); port = hostport.substr(col + 1); }

	WSADATA wsa;
	if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) { err = "net"; diag = "raw: WSAStartup failed"; return false; }
	bool ok = false;
	std::vector<std::string> ips;
	{
		addrinfo hints, *res = NULL;
		memset(&hints, 0, sizeof(hints));
		hints.ai_family = AF_INET; hints.ai_socktype = SOCK_STREAM;
		int gr = getaddrinfo(host.c_str(), port.c_str(), &hints, &res);
		if (gr != 0 || !res) diag = "raw: system DNS failed " + toStr((unsigned int)gr) + "; ";
		else {
			diag = "raw: system DNS ";
			for (addrinfo* a = res; a; a = a->ai_next) ips.push_back(inet_ntoa(((sockaddr_in*)a->ai_addr)->sin_addr));
			freeaddrinfo(res);
		}
	}
	SOCKET sock = INVALID_SOCKET;
	for (int pass = 0; pass < 2 && sock == INVALID_SOCKET; ++pass) {
		if (pass == 1) {
			// The local DNS gave nothing usable: ask Google DNS over HTTPS (by IP, so no local DNS is needed)
			ips.clear();
			std::string json, e, we;
			unsigned long wer = 0;
			if (gsWinHttpRequest("https://8.8.8.8/resolve?name=" + host + "&type=A", NULL, NULL, json, e, wer)) {
				size_t pos = 0;
				while ((pos = json.find("\"data\":\"", pos)) != std::string::npos) {
					pos += 8;
					size_t end = json.find('"', pos);
					if (end == std::string::npos) break;
					std::string v = json.substr(pos, end - pos);
					if (v.find_first_not_of("0123456789.") == std::string::npos && v.find('.') != std::string::npos) ips.push_back(v);
				}
				diag += "DoH ";
			} else diag += "DoH failed " + toStr((unsigned int)wer) + " ";
		}
		for (size_t i = 0; i < ips.size() && sock == INVALID_SOCKET; ++i) {
			diag += ips[i] + " ";
			SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
			if (s == INVALID_SOCKET) continue;
			DWORD to = 15000;
			setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char*)&to, sizeof(to));
			setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char*)&to, sizeof(to));
			sockaddr_in sa;
			memset(&sa, 0, sizeof(sa));
			sa.sin_family = AF_INET;
			sa.sin_port = htons((unsigned short)atoi(port.c_str()));
			sa.sin_addr.s_addr = inet_addr(ips[i].c_str());
			if (connect(s, (sockaddr*)&sa, sizeof(sa)) == 0) { sock = s; diag += "connected "; }
			else { diag += "(connect err " + toStr((unsigned int)WSAGetLastError()) + ") "; closesocket(s); }
		}
	}
	if (sock == INVALID_SOCKET) { err = "net"; WSACleanup(); return false; }

	std::string req = std::string(body ? "POST " : "GET ") + path + " HTTP/1.0\r\nHost: " + host +
		"\r\nUser-Agent: Mozilla/5.0 GamespaceMCPE/1.0\r\nAccept: */*\r\nConnection: close\r\n";
	if (!gsCookie.empty()) req += "Cookie: __test=" + gsCookie + "\r\n";
	if (body) {
		req += std::string("Content-Type: ") + (contentType ? contentType : "application/octet-stream") + "\r\nContent-Length: " + toStr((unsigned int)body->size()) + "\r\n";
	}
	req += "\r\n";
	if (body) req += *body;
	size_t sent = 0;
	while (sent < req.size()) {
		int n = send(sock, req.data() + sent, (int)(req.size() - sent), 0);
		if (n <= 0) break;
		sent += n;
	}
	if (sent == req.size()) {
		std::string raw;
		char buf[16384];
		int n;
		while ((n = recv(sock, buf, sizeof(buf), 0)) > 0) {
			raw.append(buf, n);
			if (raw.size() > 64u * 1024 * 1024) break;
		}
		size_t he = raw.find("\r\n\r\n");
		if (raw.compare(0, 5, "HTTP/") == 0 && he != std::string::npos) {
			int code = atoi(raw.substr(raw.find(' ') + 1, 3).c_str());
			if (code == 200) { out = raw.substr(he + 4); ok = true; }
			else err = std::string("http") + toStr(code);
		} else { err = "net"; diag += " (no HTTP reply)"; }
	} else { err = "net"; diag += " (send failed)"; }
	closesocket(sock);
	WSACleanup();
	return ok;
}

#endif
