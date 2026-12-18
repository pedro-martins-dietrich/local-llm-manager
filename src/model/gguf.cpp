#include "gguf.hpp"

#include <algorithm>
#include <fstream>
#include <map>
#include <stdexcept>

namespace llm
{
	struct Reader
	{
		std::ifstream in;
		uint64_t size;
		template <class T> T read()
		{
			T v{};
			if(!in.read(reinterpret_cast<char*>(&v), sizeof(v)))
				throw std::runtime_error("Truncated GGUF");
			return v;
		}

		void skip(uint64_t n)
		{
			auto p = in.tellg();
			if(p < 0 || uint64_t(p) > size || n > size - uint64_t(p))
				throw std::runtime_error("Invalid GGUF length");
			in.seekg(n, std::ios::cur);
		}

		std::string str(bool keep)
		{
			auto n = read<uint64_t>();
			if(!keep)
			{
				skip(n);
				return {};
			}
			if(n > 1048576)
				throw std::runtime_error("Oversized metadata string");
			std::string s(n, '\0');
			if(!in.read(s.data(), n))
				throw std::runtime_error("Truncated string");
			return s;
		}

		uint64_t value(uint32_t t, int depth = 0)
		{
			if(depth > 2)
				throw std::runtime_error("Nested metadata");
			switch(t)
			{
				case 0:
				case 1:
				case 7:
					return read<uint8_t>();
				case 2:
				case 3:
					return read<uint16_t>();
				case 4:
				case 5:
					return read<uint32_t>();
				case 6:
					skip(4);
					break;
				case 8:
					str(false);
					break;
				case 9:
				{
					auto ty = read<uint32_t>();
					auto n = read<uint64_t>();
					if(n > 10000000)
						throw std::runtime_error("Oversized array");
					for(uint64_t i = 0; i < n; ++i)
						value(ty, depth + 1);
					break;
				}
				case 10:
				case 11:
					return read<uint64_t>();
				case 12:
					skip(8);
					break;
				default:
					throw std::runtime_error("Unknown GGUF type");
			}
			return 0;
		}
	};

	Model inspect(const std::filesystem::path& path)
	{
		Model m;
		try
		{
			m.bytes = std::filesystem::file_size(path);
			Reader r{std::ifstream(path, std::ios::binary), m.bytes};
			if(r.read<uint32_t>() != 0x46554747)
				throw std::runtime_error("Not little-endian GGUF");

			uint32_t version = r.read<uint32_t>();
			if(version < 2 || version > 3)
				throw std::runtime_error("Unsupported GGUF version");
			r.read<uint64_t>();

			uint64_t n = r.read<uint64_t>();
			if(n > 1000000)
				throw std::runtime_error("Too many metadata entries");

			std::map<std::string, uint64_t> v;
			for(uint64_t i = 0; i < n; i++)
			{
				std::string k = r.str(true);
				uint32_t t = r.read<uint32_t>();
				if(k == "general.architecture" && t == 8)
					m.architecture = r.str(true);
				else
					v[k] = r.value(t);
			}
			auto get = [&](const char* k) { return v[m.architecture + "." + k]; };

			m.layers = get("block_count");
			m.context = get("context_length");
			m.heads = get("attention.head_count");
			m.kvHeads = get("attention.head_count_kv");
			m.embedding = get("embedding_length");
			m.keyLength = get("attention.key_length");
			m.valueLength = get("attention.value_length");
		}
		catch(const std::exception& e)
		{
			m.error = e.what();
		}
		return m;
	}

	std::vector<std::string> scan(const std::filesystem::path& root)
	{
		std::vector<std::string> out;
		std::error_code ec;
		if(root.empty())
			return out;

		using RecursiveDirectoryIt = std::filesystem::recursive_directory_iterator;
		using DirOptions = std::filesystem::directory_options;

		for
		(
			RecursiveDirectoryIt i{root, DirOptions::skip_permission_denied, ec}, end;
			i != end && !ec;
			i.increment(ec)
		)
		{
			if(i->is_regular_file(ec) && i->path().extension() == ".gguf")
			{
				std::u8string p = i->path().lexically_relative(root).generic_u8string();
				out.emplace_back(p.begin(), p.end());
			}
		}
		std::sort(out.begin(), out.end());
		return out;
	}
}
