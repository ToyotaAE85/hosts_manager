module;
#include "./win32_api.hpp"

export module MessageHandler;

import std;
import Localization;

export enum class MessageType {
	CriticalError,
	Error,
	Warning,
	Info,
	Confirm,
};

export namespace Localization {
	template <>
	struct TextMap<MessageType> {
		static constexpr Text map(MessageType type) noexcept {
			switch (type) {
			case MessageType::CriticalError:	return Text::MessageType_CriticalError;
			case MessageType::Error:			return Text::MessageType_Error;
			case MessageType::Warning:			return Text::MessageType_Warning;
			case MessageType::Info:				return Text::MessageType_Info;
			case MessageType::Confirm:			return Text::MessageType_Confirm;
			default:							return Text::NO_TEXT;
			}
		}
	};
}


namespace Internals {
	UINT set_flags(MessageType type) noexcept {

		UINT flags{ MB_TASKMODAL | MB_TOPMOST };

		switch (type) {
			case MessageType::CriticalError:	flags |= MB_ICONERROR | MB_OK; break;
			case MessageType::Error:			flags |= MB_ICONSTOP | MB_YESNO; break;
			case MessageType::Warning:			flags |= MB_ICONWARNING | MB_YESNO; break;
			case MessageType::Info:				flags |= MB_ICONINFORMATION | MB_OK; break;
			case MessageType::Confirm:			flags |= MB_ICONINFORMATION | MB_OKCANCEL; break;
			[[unlikely]] default:				flags |= MB_OK; break;
		}

		return flags;
	}

	std::wstring fmt_error(MessageType type, std::wstring_view text) {

		std::wstring fmt_out{ text };

		if (type != MessageType::Info && type != MessageType::Confirm) {

			if (type == MessageType::CriticalError) {
				fmt_out = std::format(L"{}\n{}", fmt_out,
					Localization::get_text(Text::MessageMisc_CriticalLabel));
			}
			else {
				if (type == MessageType::Error) {
					fmt_out = std::format(L"{}\n{}", fmt_out,
						Localization::get_text(Text::MessageMisc_ErrorLabel));
				}

				fmt_out = std::format(L"{}\n{}", fmt_out,
					Localization::get_text(Text::MessageMisc_ContinueLabel));
			}
		}

		return fmt_out;
	}
}


export namespace Message {

	int display(MessageType type, Text text) {

		UINT flags{ Internals::set_flags(type) };

		std::wstring err_str{ Localization::get_text(text) };
		err_str = Internals::fmt_error(type, err_str);

		int result{ MessageBoxExW(nullptr, err_str.c_str(), Localization::get_text(type).data(), flags, 0) };

		if (type == MessageType::CriticalError || (type == MessageType::Error && result == IDNO)) {
			PostQuitMessage(0);
			std::terminate();
		}

		return result;
	}

}