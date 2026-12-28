module;
#include "./win32_api.hpp"

export module MenuBar;

import std;

import Identifiers;
import Localization;
import MessageHandler;


template <typename T>
	requires std::is_scoped_enum_v<T> || std::is_integral_v<T>
void AppendToMenu(HMENU to, UINT flags, T uId, Text stringId = Text::NO_TEXT) {
	if (!AppendMenuW(to, flags, static_cast<UINT_PTR>(uId), Localization::get_text(stringId).data()))
		Message::display(MessageType::CriticalError, Text::CriticalError_UIFailed);
}

export namespace Menu {
	class MenuBar {

		HWND parent_{ };
		HMENU hMenu_{ };

		std::uint32_t textsize_{ };
		std::uint32_t filtermodes_{ };

	public: // hmm, passing the required data at creation.... keep for now?

		void create(HWND parent);

		LRESULT message_handler(WORD cmd);

		// updating settings requires a full recreation of the menu, call create() afterwards
		MenuBar& update_settings(std::uint32_t text_size, std::uint32_t filter_modes);

	private:

		HMENU build_menu();

		bool update_labels(HMENU hMenu);

		bool check_item(HMENU hMenu, WmId::MenuBar target, bool check);

		bool rename_item(HMENU hMenu, WmId::MenuBar id, std::wstring_view new_text);

		bool disable_item(HMENU hMenu, WmId::MenuBar id);
	};

	// ---- Function definitions

	void MenuBar::create(HWND parent) {

		parent_ = parent;
		hMenu_ = build_menu();

		SetMenu(parent_, hMenu_);
		DrawMenuBar(parent_);
	}

	MenuBar& MenuBar::update_settings(std::uint32_t text_size, std::uint32_t filter_modes) {
		textsize_ = text_size;
		filtermodes_ = filter_modes;

		return *this;
	}

	HMENU MenuBar::build_menu() {

		HMENU hMenu = CreateMenu();

		HMENU hFile{ CreatePopupMenu() };
		AppendToMenu(hFile, MF_STRING, WmId::MenuBar::File_EmptyFile, Text::File_EmptyFile);
		AppendToMenu(hFile, MF_SEPARATOR, 0);
		AppendToMenu(hFile, MF_STRING, WmId::MenuBar::File_BackupFile, Text::File_BackupFile);
		AppendToMenu(hFile, MF_STRING, WmId::MenuBar::File_RestoreFile, Text::File_RestoreFile);
		AppendToMenu(hFile, MF_SEPARATOR, 0);
		AppendToMenu(hFile, MF_STRING, WmId::MenuBar::File_Exit, Text::File_Exit);


		HMENU setText{ CreatePopupMenu() };
		AppendToMenu(setText, MF_STRING | MF_GRAYED, WmId::MenuBar::Text_ActualSize, Text::Text_ActualSize);
		AppendToMenu(setText, MF_SEPARATOR, 0);
		AppendToMenu(setText, MF_STRING, WmId::MenuBar::Text_IncreaseSize, Text::Text_IncreaseSize);
		AppendToMenu(setText, MF_STRING, WmId::MenuBar::Text_DecreaseSize, Text::Text_DecreaseSize);


		HMENU setLang{ CreatePopupMenu() };
		AppendToMenu(setLang, MF_STRING, WmId::MenuBar::Language_English, Text::Language_English);
		AppendToMenu(setLang, MF_STRING, WmId::MenuBar::Language_Spanish, Text::Language_Spanish);


		HMENU setFilter{ CreatePopupMenu() };
		AppendToMenu(setFilter, MF_STRING, WmId::MenuBar::Filter_Comments, Text::Filter_Comments);
		AppendToMenu(setFilter, MF_STRING, WmId::MenuBar::Filter_Blank, Text::Filter_Blank);
		AppendToMenu(setFilter, MF_STRING, WmId::MenuBar::Filter_Invalid, Text::Filter_Invalid);
		AppendToMenu(setFilter, MF_SEPARATOR, 0);
		AppendToMenu(setFilter, MF_STRING, WmId::MenuBar::Filter_All, Text::Filter_All);


		HMENU hSettings{ CreatePopupMenu() };
		AppendToMenu(hSettings, MF_POPUP, reinterpret_cast<UINT_PTR>(setText), Text::Settings_Text);
		AppendToMenu(hSettings, MF_POPUP, reinterpret_cast<UINT_PTR>(setLang), Text::Settings_Language);
		AppendToMenu(hSettings, MF_SEPARATOR, 0);
		AppendToMenu(hSettings, MF_POPUP, reinterpret_cast<UINT_PTR>(setFilter), Text::Settings_FilterEntries);
		AppendToMenu(hSettings, MF_STRING, WmId::MenuBar::Settings_ReloadFile, Text::Settings_ReloadFile);


		AppendToMenu(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hFile), Text::Menu_File);
		AppendToMenu(hMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hSettings), Text::Menu_Settings);

		update_labels(hMenu);

		return hMenu;
	}

	bool MenuBar::check_item(HMENU hMenu, WmId::MenuBar id, bool check) {

		MENUITEMINFOW mii{};
		mii.cbSize = sizeof(MENUITEMINFOW);
		mii.fMask = MIIM_STATE;
		mii.fState = check ? MFS_CHECKED : MFS_UNCHECKED;

		return SetMenuItemInfoW(hMenu, static_cast<UINT>(id), FALSE, &mii);
	}

	bool MenuBar::rename_item(HMENU hMenu, WmId::MenuBar id, std::wstring_view new_text) {

		MENUITEMINFOW mii{};
		mii.cbSize = sizeof(MENUITEMINFOW);
		mii.fMask = MIIM_STRING;
		mii.dwTypeData = const_cast<LPWSTR>(new_text.data());

		return SetMenuItemInfoW(hMenu, static_cast<UINT>(id), FALSE, &mii);
	}


	bool MenuBar::disable_item(HMENU hMenu, WmId::MenuBar id) {

		MENUITEMINFOW mii{};
		mii.cbSize = sizeof(MENUITEMINFOW);
		mii.fMask = MIIM_STATE;
		mii.fState = MF_DISABLED;

		return SetMenuItemInfoW(hMenu, static_cast<UINT>(id), FALSE, &mii);
	}

	bool MenuBar::update_labels(HMENU hMenu) {

		const auto language{ Language::get() };

		switch (language) {
		case LanguageType::Spanish: check_item(hMenu, WmId::MenuBar::Language_Spanish, true); break;
		default: check_item(hMenu, WmId::MenuBar::Language_English, true); break;
		}

		check_item(hMenu, WmId::MenuBar::Filter_Invalid, filtermodes_ & 1);
		check_item(hMenu, WmId::MenuBar::Filter_Blank, filtermodes_ & (1 << 1));
		check_item(hMenu, WmId::MenuBar::Filter_Comments, filtermodes_ & (1 << 2));

		if (textsize_ >= Constants::MaxTextSize)
			disable_item(hMenu, WmId::MenuBar::Text_IncreaseSize);
		else if (textsize_ <= Constants::MinTextSize)
			disable_item(hMenu, WmId::MenuBar::Text_DecreaseSize);

		const std::wstring current_size_text{ std::format(L"{}: {}",
			Localization::get_text(Text::Text_ActualSize), textsize_) };

		rename_item(hMenu, WmId::MenuBar::Text_ActualSize, current_size_text);

		return true;
	}

	//i feel like this could be simplified a lot more, hmm...

	LRESULT MenuBar::message_handler(WORD cmd) {

		const auto language{ Language::get() };
		auto wmId{ static_cast<WmId::MenuBar>(cmd) };

		switch (wmId) {
		case WmId::MenuBar::Language_English: {

			if (language != LanguageType::English)
				PostMessageW(parent_, static_cast<UINT>(WmId::Custom::Request_Language_Change), static_cast<WPARAM>(wmId), 0);

			return 0;
		}
		case WmId::MenuBar::Language_Spanish: {

			if (language != LanguageType::Spanish)
				PostMessageW(parent_, static_cast<UINT>(WmId::Custom::Request_Language_Change), static_cast<WPARAM>(wmId), 0);

			return 0;
		}
		case WmId::MenuBar::Filter_Invalid: [[fallthrough]];
		case WmId::MenuBar::Filter_Blank: [[fallthrough]];
		case WmId::MenuBar::Filter_Comments: [[fallthrough]];
		case WmId::MenuBar::Filter_All: {
			PostMessageW(parent_, static_cast<UINT>(WmId::Custom::Request_Filter_Change), static_cast<WPARAM>(wmId), 0);
			return 0;
		}
		case WmId::MenuBar::Settings_ReloadFile: {
			PostMessageW(parent_, static_cast<UINT>(WmId::Custom::Request_List_Reload), 0, 0);
			return 0;
		}
		case WmId::MenuBar::Text_IncreaseSize: [[fallthrough]];
		case WmId::MenuBar::Text_DecreaseSize: {
			PostMessageW(parent_, static_cast<UINT>(WmId::Custom::Request_TextSize_Change), static_cast<WPARAM>(wmId), 0);
			return 0;
		}
		case WmId::MenuBar::File_Exit: {
			PostMessageW(parent_, WM_CLOSE, 0, 0);
			return 0;
		}

		case WmId::MenuBar::File_EmptyFile: {
			PostMessageW(parent_, static_cast<UINT>(WmId::Custom::Request_Clear_File), 0, 0);
			return 0;
		}
		case WmId::MenuBar::File_BackupFile: {
			PostMessageW(parent_, static_cast<UINT>(WmId::Custom::Request_Backup_File), 0, 0);
			return 0;
		}
		case WmId::MenuBar::File_RestoreFile: {
			PostMessageW(parent_, static_cast<UINT>(WmId::Custom::Request_Restore_File), 0, 0);
			return 0;
		}
		default:
			break;
		}

		return 0;
	}
}
