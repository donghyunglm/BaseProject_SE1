#pragma once

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

// Small strict JSON reader shared by the GLB and world-data importers.
struct JsonData
{
	enum Type
	{
		Null,
		Number,
		String,
		Boolean,
		Array,
		Object
	} type = Null;

	double number = 0.0;
	std::string string;
	std::vector<JsonData> array;
	std::map<std::string, JsonData> object;

	const JsonData& operator[](const std::string& key) const
	{
		static const JsonData empty;
		auto found = object.find(key);
		return found == object.end() ? empty : found->second;
	}

	const JsonData& operator[](size_t index) const
	{
		if (index >= array.size())
		{
			throw std::runtime_error("JSON array index out of range");
		}
		return array[index];
	}

	int Int(int fallback = 0) const
	{
		return type == Number ? static_cast<int>(number) : fallback;
	}

	float Float(float fallback = 0.f) const
	{
		return type == Number ? static_cast<float>(number) : fallback;
	}

	std::string Text(const std::string& fallback = "") const
	{
		return type == String ? string : fallback;
	}

	bool Bool(bool fallback = false) const
	{
		return type == Boolean ? number != 0 : fallback;
	}

	static JsonData Parse(const std::string& source)
	{
		Reader reader(source);
		JsonData result = reader.Value();
		reader.Space();
		if (reader.offset != source.size())
		{
			throw std::runtime_error("Trailing JSON data");
		}
		return result;
	}

	static JsonData Load(const std::string& path)
	{
		std::ifstream input(path, std::ios::binary);
		if (!input)
		{
			throw std::runtime_error("Cannot open resource: " + path);
		}
		std::ostringstream buffer;
		buffer << input.rdbuf();
		return Parse(buffer.str());
	}

  private:
	struct Reader
	{
		const std::string& text;
		size_t offset = 0;

		explicit Reader(const std::string& source)
		    : text(source)
		{
		}

		void Space()
		{
			while (offset < text.size() && isspace(static_cast<unsigned char>(text[offset])))
			{
				++offset;
			}
		}

		char Take()
		{
			if (offset >= text.size())
			{
				throw std::runtime_error("Truncated JSON");
			}
			return text[offset++];
		}

		void Expect(char value)
		{
			Space();
			if (Take() != value)
			{
				throw std::runtime_error("Invalid JSON delimiter");
			}
		}

		unsigned Hex()
		{
			unsigned value = 0;
			for (int i = 0; i < 4; ++i)
			{
				char c = Take();
				int digit =
				    c >= '0' && c <= '9'
				        ? c - '0'
				        : (c >= 'a' && c <= 'f' ? c - 'a' + 10 : (c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1));
				if (digit < 0)
				{
					throw std::runtime_error("Invalid JSON unicode escape");
				}
				value = value * 16 + digit;
			}
			return value;
		}

		std::string StringValue()
		{
			Expect('"');
			std::string result;
			for (;;)
			{
				char c = Take();
				if (c == '"')
				{
					return result;
				}
				if (static_cast<unsigned char>(c) < 32)
				{
					throw std::runtime_error("Invalid JSON control character");
				}
				if (c != '\\')
				{
					result += c;
					continue;
				}
				c = Take();
				if (c == 'u')
				{
					unsigned code = Hex();
					if (code >= 0xd800 && code <= 0xdbff)
					{
						Expect('\\');
						Expect('u');
						unsigned low = Hex();
						if (low < 0xdc00 || low > 0xdfff)
						{
							throw std::runtime_error("Invalid unicode surrogate");
						}
						code = 0x10000 + (code - 0xd800) * 1024 + low - 0xdc00;
					}
					if (code < 0x80)
					{
						result += static_cast<char>(code);
					}
					else
					{
						int count = code < 0x800 ? 2 : (code < 0x10000 ? 3 : 4);
						result += static_cast<char>((count == 2 ? 0xc0 : (count == 3 ? 0xe0 : 0xf0)) |
						                            (code >> (6 * (count - 1))));
						for (int i = count - 2; i >= 0; --i)
						{
							result += static_cast<char>(0x80 | ((code >> (6 * i)) & 63));
						}
					}
				}
				else
				{
					switch (c)
					{
					case '"':
					case '\\':
					case '/':
						result += c;
						break;
					case 'n':
						result += '\n';
						break;
					case 'r':
						result += '\r';
						break;
					case 't':
						result += '\t';
						break;
					case 'b':
						result += '\b';
						break;
					case 'f':
						result += '\f';
						break;
					default:
						throw std::runtime_error("Invalid JSON escape");
					}
				}
			}
		}

		JsonData Value(int depth = 0)
		{
			if (depth > 128)
			{
				throw std::runtime_error("JSON nesting limit exceeded");
			}
			Space();
			if (offset == text.size())
			{
				throw std::runtime_error("Missing JSON value");
			}
			JsonData result;
			char c = text[offset];
			if (c == '"')
			{
				result.type = String;
				result.string = StringValue();
			}
			else if (c == '{' || c == '[')
			{
				++offset;
				bool isObject = c == '{';
				result.type = isObject ? Object : Array;
				char end = isObject ? '}' : ']';
				Space();
				if (offset < text.size() && text[offset] == end)
				{
					++offset;
					return result;
				}
				for (;;)
				{
					if (isObject)
					{
						std::string key = StringValue();
						Expect(':');
						result.object[key] = Value(depth + 1);
					}
					else
					{
						result.array.push_back(Value(depth + 1));
					}
					Space();
					c = Take();
					if (c == end)
					{
						break;
					}
					if (c != ',')
					{
						throw std::runtime_error("Invalid JSON collection");
					}
				}
			}
			else if (c == '-' || (c >= '0' && c <= '9'))
			{
				const char* start = text.c_str() + offset;
				char* end = NULL;
				result.type = Number;
				result.number = strtod(start, &end);
				if (end == start || !std::isfinite(result.number))
				{
					throw std::runtime_error("Invalid JSON number");
				}
				offset += end - start;
			}
			else
			{
				std::string literal = c == 't' ? "true" : (c == 'f' ? "false" : "null");
				if (text.compare(offset, literal.size(), literal) != 0)
				{
					throw std::runtime_error("Invalid JSON literal");
				}
				offset += literal.size();
				result.type = c == 'n' ? Null : Boolean;
				result.number = c == 't' ? 1 : 0;
			}
			return result;
		}
	};
};
