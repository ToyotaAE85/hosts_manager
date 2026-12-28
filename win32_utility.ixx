module;
#include "./win32_api.hpp"

export module Win32Utility;

import std;
import Localization;
import MessageHandler;

export namespace Win32Utility {

	struct WindowData {
		DWORD exStyle{ 0 };

		std::wstring_view className;
		std::wstring_view windowName{ L"" };

		DWORD style;

		std::int32_t x{ CW_USEDEFAULT };
		std::int32_t y{ CW_USEDEFAULT };
		std::int32_t width{ CW_USEDEFAULT };
		std::int32_t height{ CW_USEDEFAULT };

		HWND hParent{ nullptr };
		std::uint64_t id{ };
		HINSTANCE hInst{ nullptr };
		LPVOID lpParam{ nullptr };
	};

	struct FontData {
		std::int32_t font_height{ 0 };
		std::int32_t font_width{ 0 };

		std::int32_t escape_angle{ 0 };
		std::int32_t orientation{ 0 };

		std::int32_t font_weight{ FW_DONTCARE };

		DWORD italic{ FALSE };
		DWORD underline{ FALSE };
		DWORD strike_out{ FALSE };

		DWORD char_set{ DEFAULT_CHARSET };

		DWORD out_precision{ OUT_DEFAULT_PRECIS };
		DWORD clip_precision{ CLIP_DEFAULT_PRECIS };

		DWORD quality{ DEFAULT_QUALITY };

		DWORD pitch_family{ FF_DONTCARE };
		LPCWSTR font_name{ L"Segoe UI" };
	};

	struct FontControl {
		HFONT font;
		HWND target;
		FontData data;
	};

	HWND create_window(const WindowData& data) {

		HWND wnd{ CreateWindowExW(data.exStyle,
			data.className.data(), data.windowName.data(), data.style,
			data.x, data.y, data.width, data.height,
			data.hParent, (HMENU)data.id, data.hInst, data.lpParam)
		};

		if (!wnd)
			Message::display(MessageType::CriticalError, Text::CriticalError_UIFailed);

		return wnd;
	}

	HFONT create_font(const FontData& data) {
		HFONT fnt{
			CreateFontW(data.font_height, data.font_width, data.escape_angle, data.orientation,data.font_weight,
				data.italic, data.underline, data.strike_out, data.char_set, data.out_precision, data.clip_precision,
				data.quality, data.pitch_family, data.font_name)
		};

		if (!fnt)
			Message::display(MessageType::Error, Text::Error_FontCreationFailed);

		return fnt;
	}


	void apply_font(FontControl& input) {

		auto& [font, target, fontdata] { input };

		if (!target)
			return;

		HFONT replacement{ create_font(fontdata) };

		if (!replacement)
			return;

		HFONT prev{ font };

		font = replacement;
		SendMessageW(target, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);

		if (prev)
			DeleteObject(prev);

	}
}
