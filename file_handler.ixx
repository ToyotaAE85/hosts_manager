module;
#include "./win32_api.hpp"
#include <ShlObj.h>
#include <WS2tcpip.h>

export module FileHandler;

import std;

import Localization;
import MessageHandler;

export namespace FileContracts {

	enum class Error {
		USER_DECLINED_CREATION,
		ROAMING_APPDATA_NOT_FOUND,

		HOSTS_FILE_MISSING,
		HOSTS_FILE_COPY_FAILED,
		HOSTS_FILE_CLEAR_FAILED,
		HOSTS_FILE_EMPTY,

		BACKUP_NOT_DIRECTORY,
		BACKUP_NOT_FOUND,
		BACKUP_DIRECTORY_MISSING,

		USER_CLEANUP_ABORTED,

		FILE_WRITE_FAILED,
		FILE_OPEN_FAILED,
		FILE_MISSING,
	};

	enum class LineType {
		IPV4,
		IPV6,
		COMMENT,
		BLANK,
		INVALID,
		DELETED
	};

	struct LineData {
		std::wstring domains{};
		std::wstring ip{};
		LineType type{};
	};

	struct ErrorData {
		MessageType type{};
		FileContracts::Error err{};
	};

	template<typename T>
	using ReturnType = std::expected<T, ErrorData>;
}

namespace Internals {
	
	std::filesystem::path current_file{};


	std::wstring timestamp() {
		const auto now{ std::chrono::system_clock::now() };
		const auto local{ std::chrono::current_zone()->to_local(now) };

		return std::format(
			L"{:%Y-%m-%d_%H-%M-%S}",
			std::chrono::floor<std::chrono::seconds>(local)
		);
	}


	FileContracts::LineType validate_ip(std::wstring_view input) {

		IN_ADDR protocol_4{};

		if (InetPtonW(AF_INET, input.data(), &protocol_4) == 1)
			return FileContracts::LineType::IPV4;

		IN6_ADDR protocol_6{};

		if (InetPtonW(AF_INET6, input.data(), &protocol_6) == 1)
			return FileContracts::LineType::IPV6;

		return FileContracts::LineType::INVALID;
	}


	FileContracts::ReturnType<FileContracts::LineData> parse_line(const std::wstring& input) {

		const auto tokens{
			input
			| std::views::split(L' ')
			| std::ranges::to<std::vector<std::wstring>>()
		};

		FileContracts::LineData line{ .domains = L"", .ip = L"" };

		if (std::ranges::all_of(tokens | std::views::join, [](wchar_t c) { return std::iswspace(c); })) {
			line.type = FileContracts::LineType::BLANK;
		}
		else {

			const auto& ip_token{ tokens[0] };

			line.ip = tokens[0];

			if (line.ip.starts_with(L'#')) {
				line.type = FileContracts::LineType::COMMENT;
			}
			else {
				line.type = validate_ip(ip_token);
			}

			line.domains = tokens
				| std::views::drop(1)
				| std::views::join_with(' ')
				| std::ranges::to<std::wstring>();
		}

		return line;
	}


	FileContracts::ReturnType<std::filesystem::path> to_temp(const std::filesystem::path& original, const std::vector<FileContracts::LineData>& data) {

		auto temp{ original };
		temp.replace_extension(L".tmp");

		std::wofstream temp_file{ temp };
		temp_file.imbue(std::locale(".utf8"));

		if (!temp_file)
			return std::unexpected(FileContracts::ErrorData{ MessageType::Info, FileContracts::Error::FILE_OPEN_FAILED });

		auto vw{
			data | std::views::filter([](const auto& ln) {
				return ln.type != FileContracts::LineType::DELETED;
			})
		};

		for (const auto& line : vw) {
			temp_file << std::format(L"{} {}\n", line.ip, line.domains);

			if (!temp_file) {
				std::filesystem::remove(temp);
				return std::unexpected(FileContracts::ErrorData{ MessageType::Info, FileContracts::Error::FILE_WRITE_FAILED });
			}
		}

		temp_file.close();

		if (!temp_file) {
			std::filesystem::remove(temp);
			return std::unexpected(FileContracts::ErrorData{ MessageType::Info, FileContracts::Error::FILE_WRITE_FAILED });
		}

		return temp;
	}

}


export namespace Localization {

	template <>
	struct TextMap<FileContracts::LineType> {
		static constexpr Text map(FileContracts::LineType type) noexcept {
			switch (type) {

				case FileContracts::LineType::IPV4:    return Text::Ht_Ipv4;
				case FileContracts::LineType::IPV6:    return Text::Ht_Ipv6;
				case FileContracts::LineType::COMMENT: return Text::Ht_Comment;
				case FileContracts::LineType::BLANK:   return Text::Ht_Blank;
				case FileContracts::LineType::INVALID: return Text::Ht_Invalid;

				[[unlikely]] default:     return Text::NO_TEXT;
			}
		}
	};

	template<>
	struct TextMap<FileContracts::Error> {
		static constexpr Text map(FileContracts::Error type) noexcept {
			switch (type) {

				case FileContracts::Error::ROAMING_APPDATA_NOT_FOUND:	return Text::Error_RoamingAppDataNotFound;
				case FileContracts::Error::BACKUP_NOT_DIRECTORY:		return Text::Error_BackupNotDirectory;
				case FileContracts::Error::USER_DECLINED_CREATION:		return Text::Info_NoBackupsWithoutDir;
				case FileContracts::Error::HOSTS_FILE_EMPTY:			return Text::Info_HostsFileEmpty;
				case FileContracts::Error::BACKUP_DIRECTORY_MISSING:	return Text::Info_BackupDirectoryMissing;
				case FileContracts::Error::HOSTS_FILE_MISSING:			return Text::Warning_HostsFileMissing;
				case FileContracts::Error::HOSTS_FILE_COPY_FAILED:		return Text::Warning_HostsFileCopyFailed;
				case FileContracts::Error::HOSTS_FILE_CLEAR_FAILED:		return Text::Warning_HostsFileClearFailed;
				case FileContracts::Error::BACKUP_NOT_FOUND:			return Text::Warning_BackupNotFound;
				case FileContracts::Error::USER_CLEANUP_ABORTED:		return Text::Info_UserCleanUpAborted;

				case FileContracts::Error::FILE_WRITE_FAILED:			return Text::Info_FileWriteFailed;
				case FileContracts::Error::FILE_OPEN_FAILED:			return Text::Info_FileOpenFailed;
				case FileContracts::Error::FILE_MISSING:				return Text::Info_FileMissing;

				[[unlikely]] default:									return Text::NO_TEXT;
			}

		}
	};
}

export namespace FileHandler {

	const std::filesystem::path dir_name{ L"DegreeProjectBackup" };

	std::filesystem::path hosts{ LR"(C:\Windows\System32\drivers\etc\hosts)" };

	enum class CreateDirectoryPrompt {
		Yes,
		No
	};

	FileContracts::ReturnType<void> validate_hosts() {
		if (!std::filesystem::exists(hosts))
			return std::unexpected(FileContracts::ErrorData{ MessageType::Warning, FileContracts::Error::HOSTS_FILE_MISSING });

		if (std::filesystem::file_size(hosts) == 0)
			return std::unexpected(FileContracts::ErrorData{ MessageType::Info, FileContracts::Error::HOSTS_FILE_EMPTY });

		return {};
	}

	FileContracts::ReturnType<std::filesystem::path> get_backup_dir(CreateDirectoryPrompt obj = CreateDirectoryPrompt::Yes) {

		std::filesystem::path backup_dir{};

		LPWSTR expanded_dir{};

		if (SHGetKnownFolderPath(FOLDERID_RoamingAppData, static_cast<DWORD>(0), nullptr, &expanded_dir) != S_OK) {

			CoTaskMemFree(expanded_dir);
			return std::unexpected(FileContracts::ErrorData{ MessageType::Error, FileContracts::Error::ROAMING_APPDATA_NOT_FOUND });
		}

		backup_dir = std::filesystem::path(expanded_dir) / dir_name;
		CoTaskMemFree(expanded_dir);

		if (!std::filesystem::exists(backup_dir)) {
			if (obj == CreateDirectoryPrompt::Yes &&
				Message::display(MessageType::Confirm, Text::Confirm_CreateBackupDir) == IDOK) {
				std::filesystem::create_directory(backup_dir);
			}
			else if (obj == CreateDirectoryPrompt::No) {
				return std::unexpected(FileContracts::ErrorData{ MessageType::Info, FileContracts::Error::BACKUP_DIRECTORY_MISSING });
			}
			else {
				return std::unexpected(FileContracts::ErrorData{ MessageType::Info, FileContracts::Error::USER_DECLINED_CREATION });
			}
		}

		return backup_dir;
	}


	// we only check IF we have ANY valid backup files,
	FileContracts::ReturnType<void> backup_exists() {

		auto dir{ get_backup_dir(CreateDirectoryPrompt::No) };

		if (!dir)
			return std::unexpected(dir.error());

		if (!std::filesystem::is_directory(dir.value())) [[unlikely]]
			return std::unexpected(FileContracts::ErrorData{ MessageType::Error, FileContracts::Error::BACKUP_NOT_DIRECTORY });

		for (const auto& entry : std::filesystem::directory_iterator(dir.value())) {
			if (entry.is_regular_file()) {
				std::wstring file_name{ entry.path().filename() };

				if (file_name.starts_with(L"hosts") && file_name.ends_with(L".bak") && entry.file_size() > 0)
					return {};
			}
		}

		return std::unexpected(FileContracts::ErrorData{ MessageType::Warning, FileContracts::Error::BACKUP_NOT_FOUND });
	}


	FileContracts::ReturnType<void> backup_file() {

		auto hosts_res{ validate_hosts() };

		if (!hosts_res)
			return std::unexpected(hosts_res.error());

		auto backup_dir{ get_backup_dir() };

		if (!backup_dir)
			return std::unexpected(backup_dir.error());

		std::error_code ec{};
		std::filesystem::copy_file(hosts, backup_dir.value()
			/ std::format(L"hosts{}.bak", Internals::timestamp()), ec);

		if (ec)
			return std::unexpected(FileContracts::ErrorData{ MessageType::Warning, FileContracts::Error::HOSTS_FILE_COPY_FAILED });

		return {};
	}


	FileContracts::ReturnType<void> delete_file_contents() {

		auto hosts_res{ validate_hosts() };

		if (!hosts_res)
			return std::unexpected(hosts_res.error());

		if (Message::display(MessageType::Warning,
			Text::Warning_FileDeletionIrrevertible) == IDNO) {
			return std::unexpected(FileContracts::ErrorData{ MessageType::Info, FileContracts::Error::USER_CLEANUP_ABORTED });
		}

		auto backups{ backup_exists() };

		if (!backups && backups.error().err == FileContracts::Error::BACKUP_NOT_FOUND) {
			auto& [type, err] { backups.error() };
			if (Message::display(type, Localization::TextMap<decltype(err)>::map(err)) == IDNO) {
				return std::unexpected(FileContracts::ErrorData{ MessageType::Info, FileContracts::Error::USER_CLEANUP_ABORTED });
			}
		}

		std::error_code ec{};
		std::filesystem::resize_file(hosts, 0, ec);

		if (ec)
			return std::unexpected(FileContracts::ErrorData{ MessageType::Warning, FileContracts::Error::HOSTS_FILE_MISSING });

		return {};
	}

	std::filesystem::path from_target_file() {
		return Internals::current_file;
	}

	FileContracts::ReturnType<void> set_target_file(const std::filesystem::path& new_path) {
		if (new_path.empty())
			Internals::current_file.clear();

		if (!std::filesystem::exists(new_path))
			return std::unexpected(FileContracts::ErrorData{ MessageType::Warning, FileContracts::Error::FILE_MISSING });

		Internals::current_file = new_path;
		return {};
	}


	FileContracts::ReturnType<FileContracts::LineData> revalidate_line_data(const FileContracts::LineData& data) {
		auto res{ Internals::parse_line(std::format(L"{} {}", data.ip, data.domains)) };

		if (!res)
			return std::unexpected(res.error());

		return res.value();
	}

	FileContracts::ReturnType<std::vector<FileContracts::LineData>> load_data(std::filesystem::path obj) {

		if (obj == L"")
			obj = hosts;

		if (!std::filesystem::exists(obj))
			return std::unexpected(FileContracts::ErrorData{ MessageType::Info, FileContracts::Error::FILE_MISSING });

		std::wifstream load{ obj };
		load.imbue(std::locale(".utf8"));

		if (!load)
			return std::unexpected(FileContracts::ErrorData{ MessageType::Info, FileContracts::Error::FILE_OPEN_FAILED });

		std::vector<FileContracts::LineData> host_data{};
		std::wstring line{};

		while (std::getline(load, line)) {
			auto data{ Internals::parse_line(line) };

			if (!data)
				return std::unexpected(data.error());

			host_data.push_back(std::move(data.value()));
		}

		return host_data;
	}


	FileContracts::ReturnType<void> save_data(const std::vector<FileContracts::LineData>& data) {

		auto temp{ Internals::to_temp(hosts, data) };

		if (!temp)
			return std::unexpected(temp.error());


		std::error_code ec{};
		std::filesystem::rename(temp.value(), hosts, ec);

		if (ec) {
			std::filesystem::remove(temp.value());
			return std::unexpected(FileContracts::ErrorData{ MessageType::Info, FileContracts::Error::FILE_WRITE_FAILED });
		}

		return {};
	}

} // namespace FileHandler