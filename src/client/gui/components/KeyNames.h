#ifndef NET_MINECRAFT_CLIENT_GUI_COMPONENTS__KeyNames_H__
#define NET_MINECRAFT_CLIENT_GUI_COMPONENTS__KeyNames_H__
#include <string>
#include <cstdio>

// Readable name of a Windows virtual-key code
inline std::string keyName(int k) {
	if ((k >= 'A' && k <= 'Z') || (k >= '0' && k <= '9')) return std::string(1, (char)k);
	if (k >= 112 && k <= 123) { char b[8]; sprintf(b, "F%d", k - 111); return b; }
	if (k >= 96 && k <= 105) { char b[8]; sprintf(b, "Num%d", k - 96); return b; }
	switch (k) {
		case 0: return "-";
		case 8: return "Backspace";
		case 9: return "Tab";
		case 13: return "Enter";
		case 16: case 10: return "Shift";
		case 17: return "Ctrl";
		case 18: return "Alt";
		case 20: return "Caps";
		case 27: return "Esc";
		case 32: return "Space";
		case 33: return "PgUp";
		case 34: return "PgDn";
		case 35: return "End";
		case 36: return "Home";
		case 37: return "Left";
		case 38: return "Up";
		case 39: return "Right";
		case 40: return "Down";
		case 45: return "Insert";
		case 46: return "Delete";
		case 106: return "Num*";
		case 107: return "Num+";
		case 109: return "Num-";
		case 110: return "Num.";
		case 111: return "Num/";
		case 186: return ";";
		case 187: return "=";
		case 188: return ",";
		case 189: return "-";
		case 190: return ".";
		case 191: return "/";
		case 192: return "`";
		case 219: return "[";
		case 220: return "\\";
		case 221: return "]";
		case 222: return "'";
	}
	char b[16]; sprintf(b, "Key %d", k);
	return b;
}
#endif
