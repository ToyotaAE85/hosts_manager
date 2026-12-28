module;
#include "./win32_api.hpp"

export module ActionsMenu;

import std;

import Screen;
import Localization;
import Win32Utility;
import Identifiers;
import MessageHandler;

export namespace ActionsMenu {

	struct Buttons {
		HWND new_{ };
		HWND delete_{ };
		HWND save_{ };
		HWND apply_{ };
		HWND discard_{ };

		Buttons& initialize(HWND parent, Screen::Data screen);
		void resize(Screen::Data screendata);
		void update_labels();
		Buttons& enable_buttons(bool status);
		Buttons& set_font_height(int new_height);

	private:

		std::vector<Win32Utility::FontControl> font_data_{ };

		void assign_font_data();
		void update_labels_(HWND to, Text text);
		void resize_fallback(int y, int w, int h, Screen::Data screen);
	};


	// ---- Implementations

	Buttons& Buttons::initialize(HWND parent, Screen::Data screendata) {
		using namespace Screen;
		using namespace Win32Utility;

		Win32Utility::WindowData base{
			.exStyle = WS_EX_WINDOWEDGE,
			.className = L"BUTTON",
			.windowName = L"UNNAMED",
			.style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_VCENTER | BS_CENTER | BS_MULTILINE | BS_PUSHBUTTON,
			.y = screendata | From::Window | Dimension::Height | Percentage(90),
			.width = screendata | From::Window | Dimension::Width | Percentage(12),
			.height = screendata | From::Window | Dimension::Height | Percentage(6),
			.hParent = parent,
			.hInst = (HINSTANCE)GetWindowLongPtrW(parent, GWLP_HINSTANCE),
		};

		base.x = screendata | From::Window | Dimension::Width | Percentage(5);
		base.id = static_cast<std::uint64_t>(WmId::Control::NewEntry);
		new_ = create_window(base);


		base.x = screendata | From::Window | Dimension::Width | Percentage(44);
		base.id = static_cast<std::uint64_t>(WmId::Control::ApplyFilter);
		apply_ = create_window(base);


		base.x = screendata | From::Window | Dimension::Width | Percentage(20);
		base.style |= WS_DISABLED; // this change persists, careful down the line
		base.id = static_cast<std::uint64_t>(WmId::Control::DeleteEntry);
		delete_ = create_window(base);


		base.x = screendata | From::Window | Dimension::Width | Percentage(68);
		base.id = static_cast<std::uint64_t>(WmId::Control::SaveEntry);
		save_ = create_window(base);


		base.x = screendata | From::Window | Dimension::Width | Percentage(83);
		base.id = static_cast<std::uint64_t>(WmId::Control::DiscardChanges);
		discard_ = create_window(base);

		update_labels();

		return *this;
	}

	void Buttons::resize(Screen::Data screendata) {

		using namespace Screen;

		const int y{
			screendata | From::Window | Dimension::Height | Percentage(90)
		};

		const int w{
			screendata | From::Window | Dimension::Width | Percentage(12)
		};

		const int h{
			screendata | From::Window | Dimension::Height | Percentage(6)
		};

		HDWP hDwp{ BeginDeferWindowPos(5) };

		if (!hDwp) {
			resize_fallback(y, w, h, screendata);
			return;
		}

		hDwp = DeferWindowPos(
			hDwp, new_, nullptr,
			screendata | From::Window | Dimension::Width | Percentage(5),
			y, w, h, SWP_NOZORDER | SWP_NOACTIVATE
		);

		hDwp = DeferWindowPos(
			hDwp, delete_, nullptr,
			screendata | From::Window | Dimension::Width | Percentage(20),
			y, w, h, SWP_NOZORDER | SWP_NOACTIVATE
		);

		hDwp = DeferWindowPos(
			hDwp, apply_, nullptr,
			screendata | From::Window | Dimension::Width | Percentage(44),
			y, w, h, SWP_NOZORDER | SWP_NOACTIVATE
		);

		hDwp = DeferWindowPos(
			hDwp, save_, nullptr,
			screendata | From::Window | Dimension::Width | Percentage(68),
			y, w, h, SWP_NOZORDER | SWP_NOACTIVATE
		);

		hDwp = DeferWindowPos(
			hDwp, discard_, nullptr,
			screendata | From::Window | Dimension::Width | Percentage(83),
			y, w, h, SWP_NOZORDER | SWP_NOACTIVATE
		);

		if (hDwp != nullptr)
			EndDeferWindowPos(hDwp);
		else
			resize_fallback(y, w, h, screendata);
	}

	void Buttons::update_labels() {

		update_labels_(new_, Text::Control_NewEntry);
		update_labels_(delete_, Text::Control_DeleteEntry);
		update_labels_(apply_, Text::Control_ApplyFilter);
		update_labels_(save_, Text::Control_SaveEntry);
		update_labels_(discard_, Text::Control_DiscardChanges);

	}

	Buttons& Buttons::enable_buttons(bool status) {

		EnableWindow(save_, status);
		EnableWindow(discard_, status);
		EnableWindow(apply_, !status);

		return *this;
	}

	Buttons& Buttons::set_font_height(int new_height) {

		if (font_data_.empty())
			assign_font_data();

		for (auto& font : font_data_) {
			font.data.font_height = new_height;

			Win32Utility::apply_font(font);
		}

		return *this;
	}


	void Buttons::assign_font_data() {

		Win32Utility::FontControl ctrl{};
		auto& [font, target, data] { ctrl };

		target = new_;
		font_data_.push_back(ctrl);

		target = delete_;
		font_data_.push_back(ctrl);

		target = save_;
		font_data_.push_back(ctrl);

		target = discard_;
		font_data_.push_back(ctrl);

		target = apply_;
		data.font_weight = 500;
		font_data_.push_back(ctrl);

	}

	void Buttons::update_labels_(HWND to, Text text) {
		if (SetWindowTextW(to, Localization::get_text(text).data()) == FALSE)
			Message::display(MessageType::CriticalError, Text::CriticalError_UIFailed);
	}

	void Buttons::resize_fallback(int y, int w, int h, Screen::Data screendata) {
		using namespace Screen;

		MoveWindow(
			new_,
			screendata | From::Window | Dimension::Width | Percentage(5),
			y,
			w,
			h,
			TRUE
		);

		MoveWindow(
			delete_,
			screendata | From::Window | Dimension::Width | Percentage(20),
			y,
			w,
			h,
			TRUE
		);

		MoveWindow(
			apply_,
			screendata | From::Window | Dimension::Width | Percentage(44),
			y,
			w,
			h,
			TRUE
		);

		MoveWindow(
			save_,
			screendata | From::Window | Dimension::Width | Percentage(68),
			y,
			w,
			h,
			TRUE
		);

		MoveWindow(
			discard_,
			screendata | From::Window | Dimension::Width | Percentage(83),
			y,
			w,
			h,
			TRUE
		);
	}
} // ActionsMenu namespace