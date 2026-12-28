module;
#include "./win32_api.hpp"
#include <CommCtrl.h>
#include <ShObjIdl.h>

export module System;

import std;
import WindowBase;

import ActionsMenu;
import MessageHandler;
import Localization;
import Win32Utility;
import Screen;
import MenuBar;
import ListView;
import Identifiers;
import FileHandler;


export namespace System {

	struct Settings {
		std::uint32_t text_size{ };
		std::uint32_t filter_modes{ };
		bool changes_performed{ };
	};

	class MainWindow final : WindowBase::WindowBase {

		
		HINSTANCE hInstance_;
		
		Screen::Data screenData_;
		Settings inner_settings_;

		List::ListView listView_;
		Menu::MenuBar menuBar_;
		ActionsMenu::Buttons buttons_;

	public:

		MainWindow(HINSTANCE hInst) noexcept;

		HWND hwnd() const;

		void initialize(int nCmdShow);
		
	private:

		void handle_internal_error(const FileContracts::ErrorData& err);

		void prepare_ui();

		void handle_file_backup();

		void handle_file_cleanup();

		void handle_file_restore();

		void change_setting(WmId::Custom setting, WmId::MenuBar value);

		void resize_window_elements(std::int32_t nWidth, std::int32_t nHeight);

		void update_self_title();

		void flush_dns();

		void save_data();

		void handle_file_reload();

	protected:
		LRESULT MessageHandler(UINT msg, WPARAM wParam, LPARAM lParam) override;
	};



	// ---- Implementations

	MainWindow::MainWindow(HINSTANCE hInst) noexcept
		: hInstance_{ hInst }, screenData_{}, inner_settings_{},
		listView_{}, menuBar_{}, buttons_{} {
	}

	HWND MainWindow::hwnd() const { return hwnd_; }

	void MainWindow::initialize(int nCmdShow) {

		Language::set(LanguageType::Spanish);

		inner_settings_.text_size = 16;

		WNDCLASSEXW wnd{};
		wnd.lpfnWndProc = BaseProc;
		wnd.cbSize = sizeof(WNDCLASSEXW);
		wnd.hInstance = hInstance_;
		wnd.lpszClassName = L"MAINMENUWINDOW";

		if (!RegisterClassExW(&wnd))
			Message::display(MessageType::CriticalError, Text::CriticalError_UIFailed);

		Win32Utility::create_window({
			.className = L"MAINMENUWINDOW",
			.windowName = Localization::get_text(Text::MainMenuWindow),
			.style = WS_OVERLAPPEDWINDOW,
			.hInst = hInstance_,
			.lpParam = this
			});

		UpdateWindow(hwnd_);
		ShowWindow(hwnd_, nCmdShow);
	}

	void MainWindow::prepare_ui() {

		using namespace List;
		using namespace Localization;
		using namespace Screen;

		const auto& [textsize, filters, changes] { inner_settings_ };

		screenData_.generate(hwnd_);

		menuBar_.update_settings(textsize, filters).create(hwnd_);

		listView_.create(hwnd_).populate_columns(
			ColumnData{ .name = get_text(Text::Lv_Line), .fmt = LVCFMT_CENTER,
				.size = screenData_ | From::Window | Dimension::Width | Percentage(5) },

			ColumnData{ .name = get_text(Text::Lv_Ip), .fmt = LVCFMT_CENTER,
			.size = screenData_ | From::Window | Dimension::Width | Percentage(5) },

			ColumnData{ .name = get_text(Text::Lv_Type), .fmt = LVCFMT_CENTER,
			.size = screenData_ | From::Window | Dimension::Width | Percentage(5) },

			ColumnData{ .name = get_text(Text::Lv_Domain), .fmt = LVCFMT_LEFT,
			.size = screenData_ | From::Window | Dimension::Width | Percentage(70) })
			.populate_rows(PopulateRows::FromFile)
			.set_font_height(textsize);

		buttons_.initialize(hwnd_, screenData_)
			.set_font_height(textsize).enable_buttons(changes);

	}

	void MainWindow::handle_file_backup() {
		auto result{ FileHandler::backup_file() };

		if (!result) {
			handle_internal_error(result.error());
			return;
		}

		Message::display(MessageType::Info, Text::Info_HostsFileBacked);
	}

	// this function is a bit odd, why are we cleaning the hosts file instead of the current table... ?
	void MainWindow::handle_file_cleanup() {
		auto result{ FileHandler::delete_file_contents() };

		if (!result) {
			handle_internal_error(result.error());
			return;
		}

		Message::display(MessageType::Info, Text::Info_HostsFileCleaned);
	}

	void MainWindow::handle_file_restore() {

		using namespace Localization;

		if (inner_settings_.changes_performed) {
			if (Message::display(MessageType::Warning, Text::Warning_ChangesPending) == IDNO)
				return;
		}

		HRESULT hr{ CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE) };

		if (SUCCEEDED(hr)) {
			IFileOpenDialog* pFileMenu{};

			hr = CoCreateInstance(CLSID_FileOpenDialog,
				nullptr, CLSCTX_ALL, IID_IFileOpenDialog, reinterpret_cast<void**>(&pFileMenu));

			if (SUCCEEDED(hr)) {

				auto backup_dir{ FileHandler::get_backup_dir() };

				if (!backup_dir) {
					handle_internal_error(backup_dir.error());
					pFileMenu->Release();
					CoUninitialize();

					return;
				}

				pFileMenu->SetTitle(get_text(Text::FileOpenDialogTitle).data());
				IShellItem* psiDefaultFolder{};

				hr = SHCreateItemFromParsingName(backup_dir.value().wstring().data(),
					nullptr, IID_PPV_ARGS(&psiDefaultFolder));

				if (SUCCEEDED(hr)) {
					pFileMenu->SetFolder(psiDefaultFolder);
					psiDefaultFolder->Release();
				}

				COMDLG_FILTERSPEC flSpec{
					get_text(Text::FileOpenDialogBackupName).data(), L"*.bak"
				};

				pFileMenu->SetFileTypes(1, &flSpec);

				hr = pFileMenu->Show(hwnd_);

				if (SUCCEEDED(hr)) {
					IShellItem* psiItem{};
					hr = pFileMenu->GetResult(&psiItem);

					if (SUCCEEDED(hr)) {
						PWSTR pszFilePath{};
						hr = psiItem->GetDisplayName(SIGDN_FILESYSPATH, &pszFilePath);

						if (SUCCEEDED(hr)) {
							auto res{ FileHandler::set_target_file(pszFilePath) };
							CoTaskMemFree(pszFilePath);

							if (!res) {
								handle_internal_error(res.error());
							}
							else {
								buttons_.enable_buttons(inner_settings_.changes_performed = true);
								update_self_title();
								listView_.refresh_list(List::PopulateRows::FromFile);

								Message::display(MessageType::Info, Text::Info_BackupLoaded);

								(void)FileHandler::set_target_file(L"");
							}
						}

						psiItem->Release();
					}
				}
				pFileMenu->Release();
			}
			CoUninitialize();
		}

		return;
	}

	void MainWindow::handle_internal_error(const FileContracts::ErrorData& error) {

		auto [type, err] { error };

		int res{
			Message::display(type, Localization::TextMap<decltype(err)>{}.map(err))
		};

		if (res == IDNO)
			PostQuitMessage(0);
	}

	void MainWindow::flush_dns() {

		BOOL res{};

		STARTUPINFO si{};
		si.cb = sizeof(si);

		PROCESS_INFORMATION pi{};
		wchar_t cmd_args[]{ L"ipconfig.exe /flushdns" };

		res = CreateProcessW(NULL, cmd_args, NULL, NULL,
			FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);

		if (!res) {
			int mres{ Message::display(MessageType::Warning, Text::Warning_CreateIPCProcessFailed) };

			if (mres == IDNO)
				PostQuitMessage(0);

			return;
		}

		CloseHandle(pi.hThread);
		CloseHandle(pi.hProcess);

		Message::display(MessageType::Info, Text::Info_FilterRulesRefreshed);

	}

	void MainWindow::save_data() {

		if (!inner_settings_.changes_performed)
			return;

		auto res{ FileHandler::save_data(listView_.data()) };

		if (!res) {
			handle_internal_error(res.error());
			return;
		}

		buttons_.enable_buttons(inner_settings_.changes_performed = false);
		update_self_title();
		listView_.refresh_list(List::PopulateRows::FromFile);

		Message::display(MessageType::Info, Text::Info_FileSaveSuccess);
	}

	void MainWindow::update_self_title() {
		std::wstring title_text{ Localization::get_text(Text::MainMenuWindow) };

		if (inner_settings_.changes_performed)
			title_text = std::format(L"{} *", title_text);

		SetWindowTextW(hwnd_, title_text.c_str());
	}

	void MainWindow::change_setting(WmId::Custom setting, WmId::MenuBar value) {

		using namespace WmId;

		auto& [text_size, filter_modes, _] { inner_settings_ };

		if (setting == Custom::Request_Language_Change) {

			if (value == MenuBar::Language_Spanish)
				Language::set(LanguageType::Spanish);
			else
				Language::set(LanguageType::English);

			update_self_title();
			buttons_.update_labels();
			listView_.update_labels();
		}
		else if (setting == Custom::Request_Filter_Change) {

			if (value == MenuBar::Filter_All) {
				filter_modes ^= 0x7;
			}
			else {
				const std::uint32_t bit_shift{
					static_cast<std::uint32_t>(value) - static_cast<std::uint32_t>(MenuBar::Filter_Invalid)
				};

				filter_modes ^= (0x1 << bit_shift);
			}

			listView_.update_filters(inner_settings_.filter_modes).refresh_list(List::PopulateRows::FromMemory);
		}
		else if (setting == Custom::Request_TextSize_Change) {

			int nts{ value == MenuBar::Text_DecreaseSize ? -1 : 1 };

			text_size = std::clamp(text_size + nts, Constants::MinTextSize, Constants::MaxTextSize);

			nts = text_size + nts;

			if (nts < Constants::MinTextSize ||
				nts > Constants::MaxTextSize)
				MessageBeep(MB_OK);

			listView_.set_font_height(text_size);
			buttons_.set_font_height(text_size);

		}

		menuBar_.update_settings(text_size, filter_modes).create(hwnd_);

	}

	void MainWindow::resize_window_elements(std::int32_t nWidth, std::int32_t nHeight) {
		screenData_.regenerate_client_size(nWidth, nHeight);

		listView_.resize(screenData_);
		buttons_.resize(screenData_);
	}

	void MainWindow::handle_file_reload() {
		const auto hosts_int{ FileHandler::validate_hosts() };

		if (!hosts_int) {
			handle_internal_error(hosts_int.error());
			return;
		}

		if (inner_settings_.changes_performed)
			if (Message::display(MessageType::Warning, Text::Warning_ReloadWillOverWrite) == IDNO)
				return;

		buttons_.enable_buttons(inner_settings_.changes_performed = false);
		update_self_title();
		listView_.refresh_list(List::PopulateRows::FromFile);

		Message::display(MessageType::Info, Text::Info_ListReloadUpdate);
	}

	LRESULT MainWindow::MessageHandler(UINT msg, WPARAM wParam, LPARAM lParam) {

		using Custom = WmId::Custom;
		using Control = WmId::Control;
		using MenuBar = WmId::MenuBar;

		switch (msg) {
		case WM_CREATE: {
			prepare_ui();
			return 0;
		}
		case WM_NOTIFY: {
			LPNMHDR lpnmsg{ reinterpret_cast<LPNMHDR>(lParam) };

			if (lpnmsg->hwndFrom == listView_.hwnd())
				return listView_.message_handler(lParam);

			return 0;
		}
		case WM_SIZE: {
			resize_window_elements(LOWORD(lParam), HIWORD(lParam));
			return 0;
		}
		case WM_GETMINMAXINFO: {
			using namespace Screen;
			MINMAXINFO* mmi = reinterpret_cast<MINMAXINFO*>(lParam);

			mmi->ptMinTrackSize.x = screenData_ | From::Screen | Dimension::Width | Percentage(45);
			mmi->ptMinTrackSize.y = screenData_ | From::Screen | Dimension::Height | Percentage(50);

			return 0;
		}
		case WM_PAINT: {
			PAINTSTRUCT ps{};
			HDC hdc{ BeginPaint(hwnd_, &ps) };

			FillRect(hdc, &ps.rcPaint, reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1));

			EndPaint(hwnd_, &ps);

			return 0;
		}
		case WM_COMMAND: {
			WORD wId{ LOWORD(wParam) };

			MenuBar mId{ static_cast<MenuBar>(wId) };

			if (mId > MenuBar::Min && mId < MenuBar::Max) {
				menuBar_.message_handler(wId);
				return 0;
			}

			Control cId{ static_cast<Control>(wId) };

			if (cId == Control::ApplyFilter) {
				flush_dns();
			}
			else if (cId == Control::SaveEntry) {
				save_data();
			}
			else if (cId == Control::DiscardChanges) {
				handle_file_reload();
			}
			else if (cId == Control::NewEntry) {
				SetFocus(listView_.hwnd());
				listView_.insert_new_entry();
			}
			else if (cId == Control::DeleteEntry) {
				listView_.delete_selected_entry();
				SetFocus(hwnd_);
			}

			return 0;
		}
		case WM_CLOSE: {

			if (inner_settings_.changes_performed)
				if (Message::display(MessageType::Warning,
					Text::Warning_ChangesPending) == IDNO)
					return 0;
			break;
		}
		case WM_DESTROY: {
			PostQuitMessage(0);
			return 0;
		}
					   //case WM_ACTIVATEAPP: { // DEBUG ONLY, DO NOT RELEASE THIS!!!!!!!!
					   //	if (wParam == FALSE)
					   //		PostQuitMessage(0);
					   //	break;
					   //}
		case WM_KEYDOWN: {
			if (GetAsyncKeyState(VK_CONTROL) & 0x8000) {
				if (wParam == 'S')
					save_data();
				else if (wParam == 'R')
					handle_file_reload();
			}
			else if (wParam == VK_DOWN || wParam == VK_UP) {
				const HWND lv{ listView_.hwnd() };

				ListView_SetItemState(lv, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);

				ListView_SetItemState(lv, 0,
					LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);

				ListView_EnsureVisible(lv, 0, FALSE);

				SetFocus(lv);
				return 0;
			}
			break;
		}
		case WM_MOUSEWHEEL: {

			auto vKey{ GET_KEYSTATE_WPARAM(wParam) };
			auto mDelta{ GET_WHEEL_DELTA_WPARAM(wParam) };

			if (vKey == MK_CONTROL) {
				if (mDelta > 0) {
					change_setting(Custom::Request_TextSize_Change,
						MenuBar::Text_IncreaseSize);
				}
				else if (mDelta < 0) {
					change_setting(Custom::Request_TextSize_Change,
						MenuBar::Text_DecreaseSize);
				}
			}

			break;
		}

		case static_cast<UINT>(Custom::Request_Language_Change): {

			change_setting(Custom::Request_Language_Change, static_cast<MenuBar>(wParam));
			Message::display(MessageType::Info, Text::Info_LanguageUpdate);

			return 0;
		}
		case static_cast<UINT>(Custom::Request_Filter_Change): {

			change_setting(Custom::Request_Filter_Change, static_cast<MenuBar>(wParam));
			Message::display(MessageType::Info, Text::Info_ListRowsUpdate);

			return 0;
		}
		case static_cast<UINT>(Custom::Request_TextSize_Change): {
			change_setting(Custom::Request_TextSize_Change, static_cast<MenuBar>(wParam));
			return 0;
		}
		case static_cast<UINT>(Custom::Request_List_Reload): {
			handle_file_reload();
			return 0;
		}

		case static_cast<UINT>(Custom::Request_Clear_File): {
			handle_file_cleanup();
			return 0;
		}

		case static_cast<UINT>(Custom::Request_Backup_File): {
			handle_file_backup();
			return 0;
		}
		case static_cast<UINT>(Custom::Request_Restore_File): {
			handle_file_restore();
			return 0;
		}
		case static_cast<UINT>(Custom::ListMutated): {
			buttons_.enable_buttons(inner_settings_.changes_performed = true);
			update_self_title();
			return 0;
		}
		case static_cast<UINT>(Custom::ListSelected): {

			auto idx{ lParam };
			EnableWindow(buttons_.delete_, idx != -1);

			return 0;
		}
		case static_cast<UINT>(Custom::ListError): {
			handle_internal_error(FileContracts::ErrorData{
				static_cast<MessageType>(wParam),
				static_cast<FileContracts::Error>(lParam)
				});
			return 0;
		}
		case static_cast<UINT>(Custom::ListSave): {
			save_data();
			return 0;
		}
		case static_cast<UINT>(Custom::ListReload): {
			handle_file_reload();
			return 0;
		}
		}
		return DefWindowProcW(hwnd_, msg, wParam, lParam);
	}
}
