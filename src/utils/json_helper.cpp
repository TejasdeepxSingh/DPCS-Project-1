#include "utils/json_helper.h"
#include "utils/logger.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace SysMon {

namespace {

const JsonValue& nullValue() {
	static JsonValue null;
	return null;
}

void skipWhitespace(const std::string& str, size_t& pos) {
	while (pos < str.size() && std::isspace(static_cast<unsigned char>(str[pos]))) {
		++pos;
	}
}

char peek(const std::string& str, size_t pos) {
	return pos < str.size() ? str[pos] : '\0';
}

char nextChar(const std::string& str, size_t& pos) {
	return pos < str.size() ? str[pos++] : '\0';
}

std::string makeErrorContext(const std::string& message, size_t position) {
	std::ostringstream oss;
	oss << message << " at position " << position;
	return oss.str();
}

Result<JsonValue> parseValueInternal(const std::string& str, size_t& pos);

Result<JsonValue> parseStringInternal(const std::string& str, size_t& pos) {
	std::string result;
	if (peek(str, pos) != '"') {
				return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Expected '\"'", pos));
	}
	++pos; // skip opening quote

	while (pos < str.size()) {
		char c = nextChar(str, pos);
		if (c == '"') {
			return JsonValue(result);
		}
		if (c == '\\') {
			if (pos >= str.size()) {
				return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Incomplete escape sequence", pos));
			}
			char esc = nextChar(str, pos);
			switch (esc) {
			case '"': result.push_back('"'); break;
			case '\\': result.push_back('\\'); break;
			case '/': result.push_back('/'); break;
			case 'b': result.push_back('\b'); break;
			case 'f': result.push_back('\f'); break;
			case 'n': result.push_back('\n'); break;
			case 'r': result.push_back('\r'); break;
			case 't': result.push_back('\t'); break;
			case 'u': {
				if (pos + 4 > str.size()) {
					return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Invalid unicode escape", pos));
				}
				uint32_t codePoint = 0;
				for (int i = 0; i < 4; ++i) {
					char ch = str[pos + i];
					codePoint <<= 4;
					if (ch >= '0' && ch <= '9') codePoint += ch - '0';
					else if (ch >= 'a' && ch <= 'f') codePoint += ch - 'a' + 10;
					else if (ch >= 'A' && ch <= 'F') codePoint += ch - 'A' + 10;
					else return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Invalid unicode digit", pos + i));
				}
				pos += 4;
				if (codePoint <= 0x7F) {
					result.push_back(static_cast<char>(codePoint));
				} else if (codePoint <= 0x7FF) {
					result.push_back(static_cast<char>(0xC0 | ((codePoint >> 6) & 0x1F)));
					result.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
				} else {
					result.push_back(static_cast<char>(0xE0 | ((codePoint >> 12) & 0x0F)));
					result.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
					result.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
				}
				break;
			}
			default:
				return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Invalid escape character", pos - 1));
			}
		} else {
			result.push_back(c);
		}
	}

	return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Unterminated string", pos));
}

Result<JsonValue> parseNumberInternal(const std::string& str, size_t& pos) {
	size_t start = pos;
	if (peek(str, pos) == '-') {
		++pos;
	}

	if (peek(str, pos) == '0') {
		++pos;
	} else {
		if (!std::isdigit(static_cast<unsigned char>(peek(str, pos)))) {
			return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Invalid number", pos));
		}
		while (std::isdigit(static_cast<unsigned char>(peek(str, pos)))) {
			++pos;
		}
	}

	bool isDouble = false;
	if (peek(str, pos) == '.') {
		isDouble = true;
		++pos;
		if (!std::isdigit(static_cast<unsigned char>(peek(str, pos)))) {
			return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Invalid fractional number", pos));
		}
		while (std::isdigit(static_cast<unsigned char>(peek(str, pos)))) {
			++pos;
		}
	}

	if (peek(str, pos) == 'e' || peek(str, pos) == 'E') {
		isDouble = true;
		++pos;
		if (peek(str, pos) == '+' || peek(str, pos) == '-') {
			++pos;
		}
		if (!std::isdigit(static_cast<unsigned char>(peek(str, pos)))) {
			return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Invalid exponent", pos));
		}
		while (std::isdigit(static_cast<unsigned char>(peek(str, pos)))) {
			++pos;
		}
	}

	std::string numberStr = str.substr(start, pos - start);
	try {
		if (isDouble) {
			double value = std::stod(numberStr);
			return JsonValue(value);
		}
		int64_t value = std::stoll(numberStr);
		return JsonValue(value);
	} catch (...) {
		return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Failed to parse number", start));
	}
}

Result<JsonValue> parseLiteralInternal(const std::string& str, size_t& pos, const std::string& literal, const JsonValue& value) {
	if (str.compare(pos, literal.size(), literal) == 0) {
		pos += literal.size();
		return value;
	}
	return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Unexpected literal", pos));
}

Result<JsonValue> parseArrayInternal(const std::string& str, size_t& pos) {
	JsonValue::Array array;
	if (nextChar(str, pos) != '[') {
		return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Expected '['", pos));
	}
	skipWhitespace(str, pos);
	if (peek(str, pos) == ']') {
		++pos;
		return JsonValue(array);
	}

	while (pos < str.size()) {
		auto valueResult = parseValueInternal(str, pos);
		if (valueResult.hasError()) {
			return valueResult;
		}
		array.push_back(valueResult.value());
		skipWhitespace(str, pos);

		char c = peek(str, pos);
		if (c == ',') {
			++pos;
			skipWhitespace(str, pos);
			continue;
		}
		if (c == ']') {
			++pos;
			return JsonValue(array);
		}
		return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Expected ',' or ']'", pos));
	}

	return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Unterminated array", pos));
}

Result<JsonValue> parseObjectInternal(const std::string& str, size_t& pos) {
	JsonValue::Object object;
	if (nextChar(str, pos) != '{') {
		return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Expected '{'", pos));
	}
	skipWhitespace(str, pos);
	if (peek(str, pos) == '}') {
		++pos;
		return JsonValue(object);
	}

	while (pos < str.size()) {
		skipWhitespace(str, pos);
		auto keyResult = parseStringInternal(str, pos);
		if (keyResult.hasError()) {
			return keyResult;
		}
		std::string key = keyResult.value().asString();

		skipWhitespace(str, pos);
		if (nextChar(str, pos) != ':') {
			return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Expected ':'", pos));
		}

		skipWhitespace(str, pos);
		auto valueResult = parseValueInternal(str, pos);
		if (valueResult.hasError()) {
			return valueResult;
		}
		object.emplace(std::move(key), valueResult.value());

		skipWhitespace(str, pos);
		char c = peek(str, pos);
		if (c == ',') {
			++pos;
			continue;
		}
		if (c == '}') {
			++pos;
			return JsonValue(object);
		}
		return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Expected ',' or '}'", pos));
	}

	return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Unterminated object", pos));
}

Result<JsonValue> parseValueInternal(const std::string& str, size_t& pos) {
	skipWhitespace(str, pos);
	char c = peek(str, pos);
	switch (c) {
	case '"':
		return parseStringInternal(str, pos);
	case '{':
		return parseObjectInternal(str, pos);
	case '[':
		return parseArrayInternal(str, pos);
	case 't':
		return parseLiteralInternal(str, pos, "true", JsonValue(true));
	case 'f':
		return parseLiteralInternal(str, pos, "false", JsonValue(false));
	case 'n':
		return parseLiteralInternal(str, pos, "null", JsonValue());
	case '-':
	case '0': case '1': case '2': case '3': case '4':
	case '5': case '6': case '7': case '8': case '9':
		return parseNumberInternal(str, pos);
	default:
		break;
	}
	return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Unexpected character", pos));
}

std::string toLowerCopy(const std::string& value) {
	std::string copy = value;
	std::transform(copy.begin(), copy.end(), copy.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
	return copy;
}

template<typename T>
T clampValue(T value, T minVal, T maxVal) {
	return std::max(minVal, std::min(maxVal, value));
}

} // namespace

// JsonValue implementation

bool JsonValue::asBool() const {
	if (auto v = std::get_if<bool>(&value_)) {
		return *v;
	}
	if (auto v = std::get_if<int64_t>(&value_)) {
		return *v != 0;
	}
	if (auto v = std::get_if<double>(&value_)) {
		return *v != 0.0;
	}
	if (auto v = std::get_if<std::string>(&value_)) {
		auto lowered = toLowerCopy(*v);
		return lowered == "true" || (!v->empty() && lowered != "false");
	}
	return false;
}

int64_t JsonValue::asInt() const {
	if (auto v = std::get_if<int64_t>(&value_)) {
		return *v;
	}
	if (auto v = std::get_if<double>(&value_)) {
		return static_cast<int64_t>(*v);
	}
	if (auto v = std::get_if<bool>(&value_)) {
		return *v ? 1 : 0;
	}
	if (auto v = std::get_if<std::string>(&value_)) {
		try {
			return std::stoll(*v);
		} catch (...) {
			return 0;
		}
	}
	return 0;
}

double JsonValue::asDouble() const {
	if (auto v = std::get_if<double>(&value_)) {
		return *v;
	}
	if (auto v = std::get_if<int64_t>(&value_)) {
		return static_cast<double>(*v);
	}
	if (auto v = std::get_if<bool>(&value_)) {
		return *v ? 1.0 : 0.0;
	}
	if (auto v = std::get_if<std::string>(&value_)) {
		try {
			return std::stod(*v);
		} catch (...) {
			return 0.0;
		}
	}
	return 0.0;
}

std::string JsonValue::asString() const {
	if (auto v = std::get_if<std::string>(&value_)) {
		return *v;
	}
	if (auto v = std::get_if<int64_t>(&value_)) {
		return std::to_string(*v);
	}
	if (auto v = std::get_if<double>(&value_)) {
		std::ostringstream oss;
		oss << *v;
		return oss.str();
	}
	if (auto v = std::get_if<bool>(&value_)) {
		return *v ? "true" : "false";
	}
	if (auto v = std::get_if<std::nullptr_t>(&value_)) {
		(void)v;
		return "null";
	}
	return std::string();
}

const JsonValue::Array& JsonValue::asArray() const {
	if (!isArray()) {
		throw std::runtime_error("JsonValue is not an array");
	}
	return std::get<Array>(value_);
}

JsonValue::Array& JsonValue::asArray() {
	if (!isArray()) {
		value_ = Array{};
		type_ = Type::Array;
	}
	return std::get<Array>(value_);
}

const JsonValue::Object& JsonValue::asObject() const {
	if (!isObject()) {
		throw std::runtime_error("JsonValue is not an object");
	}
	return std::get<Object>(value_);
}

JsonValue::Object& JsonValue::asObject() {
	if (!isObject()) {
		value_ = Object{};
		type_ = Type::Object;
	}
	return std::get<Object>(value_);
}

bool JsonValue::asBool(bool defaultValue) const {
	return isNull() ? defaultValue : asBool();
}

int64_t JsonValue::asInt(int64_t defaultValue) const {
	return isNull() ? defaultValue : asInt();
}

double JsonValue::asDouble(double defaultValue) const {
	return isNull() ? defaultValue : asDouble();
}

std::string JsonValue::asString(const std::string& defaultValue) const {
	return isNull() ? defaultValue : asString();
}

size_t JsonValue::size() const {
	if (isArray()) {
		return std::get<Array>(value_).size();
	}
	if (isObject()) {
		return std::get<Object>(value_).size();
	}
	return 0;
}

JsonValue& JsonValue::operator[](size_t index) {
	Array& arr = asArray();
	if (index >= arr.size()) {
		arr.resize(index + 1);
	}
	return arr[index];
}

const JsonValue& JsonValue::operator[](size_t index) const {
	if (!isArray()) {
		return nullValue();
	}
	const Array& arr = std::get<Array>(value_);
	if (index >= arr.size()) {
		return nullValue();
	}
	return arr[index];
}

void JsonValue::push_back(const JsonValue& value) {
	asArray().push_back(value);
}

JsonValue& JsonValue::operator[](const std::string& key) {
	Object& obj = asObject();
	return obj[key];
}

const JsonValue& JsonValue::operator[](const std::string& key) const {
	if (!isObject()) {
		return nullValue();
	}
	const Object& obj = std::get<Object>(value_);
	auto it = obj.find(key);
	if (it == obj.end()) {
		return nullValue();
	}
	return it->second;
}

bool JsonValue::hasKey(const std::string& key) const {
	if (!isObject()) {
		return false;
	}
	const Object& obj = std::get<Object>(value_);
	return obj.find(key) != obj.end();
}

void JsonValue::insert(const std::string& key, const JsonValue& value) {
	asObject()[key] = value;
}

std::string JsonValue::escapeString(const std::string& str) const {
	std::ostringstream oss;
	for (char c : str) {
		switch (c) {
		case '"': oss << "\\\""; break;
		case '\\': oss << "\\\\"; break;
		case '\b': oss << "\\b"; break;
		case '\f': oss << "\\f"; break;
		case '\n': oss << "\\n"; break;
		case '\r': oss << "\\r"; break;
		case '\t': oss << "\\t"; break;
		default:
			if (static_cast<unsigned char>(c) < 0x20) {
				oss << "\\u" << std::hex << std::uppercase << std::setw(4) << std::setfill('0')
					<< static_cast<int>(static_cast<unsigned char>(c)) << std::dec << std::nouppercase;
			} else {
				oss << c;
			}
		}
	}
	return oss.str();
}

std::string JsonValue::addIndent(int level) const {
	return std::string(static_cast<size_t>(level) * 2, ' ');
}

std::string JsonValue::toString(bool pretty, int indent) const {
	std::ostringstream oss;
	switch (type_) {
	case Type::Null:
		oss << "null";
		break;
	case Type::Boolean:
		oss << (std::get<bool>(value_) ? "true" : "false");
		break;
	case Type::Integer:
		oss << std::get<int64_t>(value_);
		break;
	case Type::Double:
		oss << std::get<double>(value_);
		break;
	case Type::String:
		oss << '"' << escapeString(std::get<std::string>(value_)) << '"';
		break;
	case Type::Array: {
		const auto& arr = std::get<Array>(value_);
		if (arr.empty()) {
			oss << "[]";
			break;
		}
		oss << '[';
		if (pretty) {
			oss << '\n';
		}
		for (size_t i = 0; i < arr.size(); ++i) {
			if (pretty) {
				oss << addIndent(indent + 1);
			}
			oss << arr[i].toString(pretty, indent + 1);
			if (i + 1 < arr.size()) {
				oss << (pretty ? ",\n" : ",");
			}
		}
		if (pretty) {
			oss << '\n' << addIndent(indent);
		}
		oss << ']';
		break;
	}
	case Type::Object: {
		const auto& obj = std::get<Object>(value_);
		if (obj.empty()) {
			oss << "{}";
			break;
		}
		oss << '{';
		if (pretty) {
			oss << '\n';
		}
		size_t count = 0;
		for (const auto& [key, val] : obj) {
			if (pretty) {
				oss << addIndent(indent + 1);
			}
			oss << '"' << escapeString(key) << '"' << ':';
			if (pretty) {
				oss << ' ';
			}
			oss << val.toString(pretty, indent + 1);
			if (++count < obj.size()) {
				oss << (pretty ? ",\n" : ",");
			}
		}
		if (pretty) {
			oss << '\n' << addIndent(indent);
		}
		oss << '}';
		break;
	}
	}
	return oss.str();
}

Result<JsonValue> JsonValue::parse(const std::string& jsonStr) {
	size_t pos = 0;
	auto result = parseValueInternal(jsonStr, pos);
	if (result.hasError()) {
		return result;
	}
	skipWhitespace(jsonStr, pos);
	if (pos != jsonStr.size()) {
		return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Unexpected trailing characters", pos));
	}
	return result;
}

// JsonHelper implementation

JsonValue JsonHelper::createArray() {
	return JsonValue(JsonValue::Array{});
}

JsonValue JsonHelper::createObject() {
	return JsonValue(JsonValue::Object{});
}

std::string JsonHelper::timestampToString(const std::chrono::system_clock::time_point& tp) {
	auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(tp.time_since_epoch());
	auto seconds = std::chrono::duration_cast<std::chrono::seconds>(duration);
	auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(duration - seconds).count();

	std::time_t time = seconds.count();
	std::tm tm{};
#ifdef _WIN32
	gmtime_s(&tm, &time);
#else
	gmtime_r(&time, &tm);
#endif

	std::ostringstream oss;
	oss << std::put_time(&tm, "%Y-%m-%dT%H:%M:%S") << '.'
		<< std::setw(3) << std::setfill('0') << millis << 'Z';
	return oss.str();
}

std::chrono::system_clock::time_point JsonHelper::timestampFromString(const std::string& str) {
	if (str.empty()) {
		return std::chrono::system_clock::now();
	}

	std::tm tm{};
	std::istringstream iss(str.substr(0, 19));
	iss >> std::get_time(&tm, "%Y-%m-%dT%H:%M:%S");
	if (iss.fail()) {
		return std::chrono::system_clock::now();
	}

	size_t dotPos = str.find('.');
	int milliseconds = 0;
	if (dotPos != std::string::npos) {
		size_t end = str.find_first_of("Zz", dotPos);
		std::string msStr = str.substr(dotPos + 1, end == std::string::npos ? std::string::npos : end - dotPos - 1);
		if (!msStr.empty()) {
			if (msStr.size() > 3) {
				msStr = msStr.substr(0, 3);
			}
			while (msStr.size() < 3) {
				msStr.push_back('0');
			}
			try {
				milliseconds = std::stoi(msStr);
			} catch (...) {
				milliseconds = 0;
			}
		}
	}

#ifdef _WIN32
	time_t tt = _mkgmtime(&tm);
#else
	time_t tt = timegm(&tm);
#endif
	auto base = std::chrono::system_clock::from_time_t(tt);
	return base + std::chrono::milliseconds(milliseconds);
}

Result<JsonValue> JsonHelper::parseFile(const std::string& filePath) {
	std::ifstream ifs(filePath, std::ios::binary);
	if (!ifs.is_open()) {
		return Result<JsonValue>(ErrorCode::FileNotFound, "Unable to open file: " + filePath);
	}
	std::ostringstream buffer;
	buffer << ifs.rdbuf();
	return JsonValue::parse(buffer.str());
}

bool JsonHelper::writeFile(const std::string& filePath, const JsonValue& json, bool pretty) {
	std::ofstream ofs(filePath, std::ios::binary | std::ios::trunc);
	if (!ofs.is_open()) {
		return false;
	}
	ofs << json.toString(pretty);
	return ofs.good();
}

bool JsonHelper::validateSchema(const JsonValue& json, const JsonValue& schema) {
	(void)schema;
	// Basic structural validation: ensure json is object if schema is object
	if (schema.isObject()) {
		if (!json.isObject()) {
			return false;
		}
		for (const auto& [key, rule] : schema.asObject()) {
			if (rule.hasKey("required") && rule["required"].asBool(false)) {
				if (!json.hasKey(key)) {
					return false;
				}
			}
		}
	}
	return true;
}

std::vector<std::string> JsonHelper::getValidationErrors(const JsonValue& json, const JsonValue& schema) {
	std::vector<std::string> errors;
	if (!validateSchema(json, schema)) {
		errors.emplace_back("JSON does not conform to schema");
	}
	return errors;
}

JsonValue JsonHelper::fromMetricSample(const MetricSample& sample) {
	JsonValue json = createObject();
	json["timestamp"] = timestampToString(sample.timestamp);
	json["cpuTotalPercent"] = sample.cpuTotalPercent;
	json["numCores"] = static_cast<int64_t>(sample.numCores);

	JsonValue cores = createArray();
	for (size_t i = 0; i < sample.numCores && i < MAX_CPU_CORES; ++i) {
		cores.push_back(JsonValue(sample.cpuPerCorePercent[i]));
	}
	json["cpuPerCorePercent"] = cores;

	json["memUsedBytes"] = static_cast<int64_t>(sample.memUsedBytes);
	json["memTotalBytes"] = static_cast<int64_t>(sample.memTotalBytes);
	json["memAvailableBytes"] = static_cast<int64_t>(sample.memAvailableBytes);
	json["pageFileUsedBytes"] = static_cast<int64_t>(sample.pageFileUsedBytes);
	json["pageFileTotalBytes"] = static_cast<int64_t>(sample.pageFileTotalBytes);

	json["diskReadBps"] = static_cast<int64_t>(sample.diskReadBps);
	json["diskWriteBps"] = static_cast<int64_t>(sample.diskWriteBps);
	json["diskQueueLength"] = static_cast<int64_t>(sample.diskQueueLength);

	json["netUpBps"] = static_cast<int64_t>(sample.netUpBps);
	json["netDownBps"] = static_cast<int64_t>(sample.netDownBps);
	json["netConnectionCount"] = static_cast<int64_t>(sample.netConnectionCount);

	json["systemLoadPercent"] = sample.systemLoadPercent;
	json["processCount"] = static_cast<int64_t>(sample.processCount);
	json["threadCount"] = static_cast<int64_t>(sample.threadCount);
	json["handleCount"] = static_cast<int64_t>(sample.handleCount);

	return json;
}

Result<MetricSample> JsonHelper::toMetricSample(const JsonValue& json) {
	if (!json.isObject()) {
		return Result<MetricSample>(ErrorCode::InvalidArgument, "MetricSample JSON must be an object");
	}

	try {
		MetricSample sample;
		if (json.hasKey("timestamp")) {
			sample.timestamp = timestampFromString(json["timestamp"].asString());
		}
		sample.cpuTotalPercent = static_cast<float>(json["cpuTotalPercent"].asDouble(0.0));
		sample.numCores = static_cast<uint8_t>(json["numCores"].asInt(0));

		if (json.hasKey("cpuPerCorePercent") && json["cpuPerCorePercent"].isArray()) {
			const auto& coreArray = json["cpuPerCorePercent"].asArray();
			size_t count = std::min(coreArray.size(), static_cast<size_t>(MAX_CPU_CORES));
			for (size_t i = 0; i < count; ++i) {
				sample.cpuPerCorePercent[i] = static_cast<float>(coreArray[i].asDouble(0.0));
			}
		}

		sample.memUsedBytes = static_cast<uint64_t>(json["memUsedBytes"].asInt(0));
		sample.memTotalBytes = static_cast<uint64_t>(json["memTotalBytes"].asInt(0));
		sample.memAvailableBytes = static_cast<uint64_t>(json["memAvailableBytes"].asInt(0));
		sample.pageFileUsedBytes = static_cast<uint64_t>(json["pageFileUsedBytes"].asInt(0));
		sample.pageFileTotalBytes = static_cast<uint64_t>(json["pageFileTotalBytes"].asInt(0));

		sample.diskReadBps = static_cast<uint64_t>(json["diskReadBps"].asInt(0));
		sample.diskWriteBps = static_cast<uint64_t>(json["diskWriteBps"].asInt(0));
		sample.diskQueueLength = static_cast<uint64_t>(json["diskQueueLength"].asInt(0));

		sample.netUpBps = static_cast<uint64_t>(json["netUpBps"].asInt(0));
		sample.netDownBps = static_cast<uint64_t>(json["netDownBps"].asInt(0));
		sample.netConnectionCount = static_cast<uint32_t>(json["netConnectionCount"].asInt(0));

		sample.systemLoadPercent = static_cast<float>(json["systemLoadPercent"].asDouble(0.0));
		sample.processCount = static_cast<uint32_t>(json["processCount"].asInt(0));
		sample.threadCount = static_cast<uint32_t>(json["threadCount"].asInt(0));
		sample.handleCount = static_cast<uint64_t>(json["handleCount"].asInt(0));

		return Result<MetricSample>(sample);
	} catch (...) {
		return Result<MetricSample>(ErrorCode::InvalidConfiguration, "Failed to parse MetricSample JSON");
	}
}

JsonValue JsonHelper::fromProcessRow(const ProcessRow& process) {
	JsonValue json = createObject();
	json["pid"] = static_cast<int64_t>(process.pid);
	json["parentPid"] = static_cast<int64_t>(process.parentPid);
	json["name"] = std::string(process.name);
	json["executablePath"] = std::string(process.executablePath);
	json["cpuPercent"] = process.cpuPercent;
	json["memPercent"] = process.memPercent;
	json["memPrivateBytes"] = static_cast<int64_t>(process.memPrivateBytes);
	json["memWorkingSetBytes"] = static_cast<int64_t>(process.memWorkingSetBytes);
	json["memVirtualBytes"] = static_cast<int64_t>(process.memVirtualBytes);
	json["diskReadBps"] = static_cast<int64_t>(process.diskReadBps);
	json["diskWriteBps"] = static_cast<int64_t>(process.diskWriteBps);
	json["netSendBps"] = static_cast<int64_t>(process.netSendBps);
	json["netReceiveBps"] = static_cast<int64_t>(process.netReceiveBps);
	json["status"] = static_cast<int>(process.status);
	json["priority"] = static_cast<int>(process.priority);
	json["threadCount"] = static_cast<int64_t>(process.threadCount);
	json["handleCount"] = static_cast<int64_t>(process.handleCount);
	json["startTime"] = timestampToString(process.startTime);
	json["cpuTimeMs"] = static_cast<int64_t>(process.cpuTimeMs);
	json["isAccessible"] = process.isAccessible;
	json["isSystem"] = process.isSystem;
	json["isProtected"] = process.isProtected;
	return json;
}

Result<ProcessRow> JsonHelper::toProcessRow(const JsonValue& json) {
	if (!json.isObject()) {
		return Result<ProcessRow>(ErrorCode::InvalidArgument, "ProcessRow JSON must be an object");
	}

	try {
		ProcessRow row;
		row.pid = static_cast<uint32_t>(json["pid"].asInt(0));
		row.parentPid = static_cast<uint32_t>(json["parentPid"].asInt(0));

		std::string nameStr = json["name"].asString("");
		std::string pathStr = json["executablePath"].asString("");
		std::strncpy(row.name, nameStr.c_str(), sizeof(row.name) - 1);
		std::strncpy(row.executablePath, pathStr.c_str(), sizeof(row.executablePath) - 1);
		row.name[sizeof(row.name) - 1] = '\0';
		row.executablePath[sizeof(row.executablePath) - 1] = '\0';

		row.cpuPercent = static_cast<float>(json["cpuPercent"].asDouble(0.0));
		row.memPercent = static_cast<float>(json["memPercent"].asDouble(0.0));
		row.memPrivateBytes = static_cast<uint64_t>(json["memPrivateBytes"].asInt(0));
		row.memWorkingSetBytes = static_cast<uint64_t>(json["memWorkingSetBytes"].asInt(0));
		row.memVirtualBytes = static_cast<uint64_t>(json["memVirtualBytes"].asInt(0));
		row.diskReadBps = static_cast<uint64_t>(json["diskReadBps"].asInt(0));
		row.diskWriteBps = static_cast<uint64_t>(json["diskWriteBps"].asInt(0));
		row.netSendBps = static_cast<uint64_t>(json["netSendBps"].asInt(0));
		row.netReceiveBps = static_cast<uint64_t>(json["netReceiveBps"].asInt(0));
		row.status = static_cast<ProcessStatus>(json["status"].asInt(static_cast<int>(ProcessStatus::Unknown)));
		row.priority = static_cast<ProcessPriority>(json["priority"].asInt(static_cast<int>(ProcessPriority::Unknown)));
		row.threadCount = static_cast<uint32_t>(json["threadCount"].asInt(0));
		row.handleCount = static_cast<uint32_t>(json["handleCount"].asInt(0));
		if (json.hasKey("startTime")) {
			row.startTime = timestampFromString(json["startTime"].asString());
		}
		row.cpuTimeMs = static_cast<uint64_t>(json["cpuTimeMs"].asInt(0));
		row.isAccessible = json["isAccessible"].asBool(false);
		row.isSystem = json["isSystem"].asBool(false);
		row.isProtected = json["isProtected"].asBool(false);

		return Result<ProcessRow>(row);
	} catch (...) {
		return Result<ProcessRow>(ErrorCode::InvalidConfiguration, "Failed to parse ProcessRow JSON");
	}
}

JsonValue JsonHelper::fromSettings(const Settings& settings) {
	JsonValue json = createObject();

	json["refreshIntervalMs"] = static_cast<int64_t>(settings.refreshIntervalMs);
	json["historyLength"] = static_cast<int64_t>(settings.historyLength);
	json["maxProcessCount"] = static_cast<int64_t>(settings.maxProcessCount);
	json["lowResourceMode"] = settings.lowResourceMode;

	json["theme"] = settings.theme;
	json["enableGraphs"] = settings.enableGraphs;
	json["sortColumn"] = static_cast<int>(settings.sortColumn);
	json["sortAscending"] = settings.sortAscending;
	json["showProtectedProcesses"] = settings.showProtectedProcesses;
	json["uiRefreshRate"] = static_cast<int64_t>(settings.uiRefreshRate);

	json["logEnabled"] = settings.logEnabled;
	json["logPath"] = settings.logPath;
	json["maxLogFileSize"] = static_cast<int64_t>(settings.maxLogFileSize);
	json["logRotationCount"] = static_cast<int64_t>(settings.logRotationCount);
	json["autoSaveInterval"] = static_cast<int64_t>(settings.autoSaveInterval);
	json["enableDebugLogging"] = settings.enableDebugLogging;

	json["enableSmoothingEMA"] = settings.enableSmoothingEMA;
	json["smoothingAlpha"] = settings.smoothingAlpha;
	json["memoryThresholdWarning"] = settings.memoryThresholdWarning;
	json["cpuThresholdWarning"] = settings.cpuThresholdWarning;
	json["diskThresholdWarning"] = settings.diskThresholdWarning;
	json["networkThresholdWarning"] = settings.networkThresholdWarning;

	json["confirmProcessTermination"] = settings.confirmProcessTermination;
	json["enableProcessFiltering"] = settings.enableProcessFiltering;
	json["processTerminationTimeout"] = static_cast<int64_t>(settings.processTerminationTimeout);
	json["enableAutoResourceManagement"] = settings.enableAutoResourceManagement;

	json["enablePerformanceProfiling"] = settings.enablePerformanceProfiling;
	json["cpuCoreCount"] = static_cast<int64_t>(settings.cpuCoreCount);
	json["enableKeyboardShortcuts"] = settings.enableKeyboardShortcuts;
	json["windowTitle"] = settings.windowTitle;
	json["enableSystemTrayIntegration"] = settings.enableSystemTrayIntegration;

	return json;
}

Result<Settings> JsonHelper::toSettings(const JsonValue& json) {
	if (!json.isObject()) {
		return Result<Settings>(ErrorCode::InvalidArgument, "Settings JSON must be an object");
	}

	try {
		Settings settings;

		settings.refreshIntervalMs = static_cast<uint32_t>(json["refreshIntervalMs"].asInt(settings.refreshIntervalMs));
		settings.historyLength = static_cast<uint32_t>(json["historyLength"].asInt(settings.historyLength));
		settings.maxProcessCount = static_cast<uint32_t>(json["maxProcessCount"].asInt(settings.maxProcessCount));
		settings.lowResourceMode = json["lowResourceMode"].asBool(settings.lowResourceMode);

		settings.theme = json["theme"].asString(settings.theme);
		settings.enableGraphs = json["enableGraphs"].asBool(settings.enableGraphs);
		settings.sortColumn = static_cast<ProcessSortColumn>(json["sortColumn"].asInt(static_cast<int>(settings.sortColumn)));
		settings.sortAscending = json["sortAscending"].asBool(settings.sortAscending);
		settings.showProtectedProcesses = json["showProtectedProcesses"].asBool(settings.showProtectedProcesses);
		settings.uiRefreshRate = static_cast<uint32_t>(json["uiRefreshRate"].asInt(settings.uiRefreshRate));

		settings.logEnabled = json["logEnabled"].asBool(settings.logEnabled);
		settings.logPath = json["logPath"].asString(settings.logPath);
		settings.maxLogFileSize = static_cast<uint64_t>(json["maxLogFileSize"].asInt(static_cast<int64_t>(settings.maxLogFileSize)));
		settings.logRotationCount = static_cast<uint32_t>(json["logRotationCount"].asInt(settings.logRotationCount));
		settings.autoSaveInterval = static_cast<uint32_t>(json["autoSaveInterval"].asInt(settings.autoSaveInterval));
		settings.enableDebugLogging = json["enableDebugLogging"].asBool(settings.enableDebugLogging);

		settings.enableSmoothingEMA = json["enableSmoothingEMA"].asBool(settings.enableSmoothingEMA);
		settings.smoothingAlpha = static_cast<float>(json["smoothingAlpha"].asDouble(settings.smoothingAlpha));
		settings.memoryThresholdWarning = static_cast<float>(json["memoryThresholdWarning"].asDouble(settings.memoryThresholdWarning));
		settings.cpuThresholdWarning = static_cast<float>(json["cpuThresholdWarning"].asDouble(settings.cpuThresholdWarning));
		settings.diskThresholdWarning = static_cast<float>(json["diskThresholdWarning"].asDouble(settings.diskThresholdWarning));
		settings.networkThresholdWarning = static_cast<float>(json["networkThresholdWarning"].asDouble(settings.networkThresholdWarning));

		settings.confirmProcessTermination = json["confirmProcessTermination"].asBool(settings.confirmProcessTermination);
		settings.enableProcessFiltering = json["enableProcessFiltering"].asBool(settings.enableProcessFiltering);
		settings.processTerminationTimeout = static_cast<uint32_t>(json["processTerminationTimeout"].asInt(settings.processTerminationTimeout));
		settings.enableAutoResourceManagement = json["enableAutoResourceManagement"].asBool(settings.enableAutoResourceManagement);

		settings.enablePerformanceProfiling = json["enablePerformanceProfiling"].asBool(settings.enablePerformanceProfiling);
		settings.cpuCoreCount = static_cast<uint32_t>(json["cpuCoreCount"].asInt(settings.cpuCoreCount));
		settings.enableKeyboardShortcuts = json["enableKeyboardShortcuts"].asBool(settings.enableKeyboardShortcuts);
		settings.windowTitle = json["windowTitle"].asString(settings.windowTitle);
		settings.enableSystemTrayIntegration = json["enableSystemTrayIntegration"].asBool(settings.enableSystemTrayIntegration);

		settings.validate();
		return Result<Settings>(settings);
	} catch (...) {
		return Result<Settings>(ErrorCode::InvalidConfiguration, "Failed to parse Settings JSON");
	}
}

std::string JsonHelper::getParseErrorString(const std::string& error, size_t position) {
	std::ostringstream oss;
	oss << error << " (position " << position << ")";
	return oss.str();
}

Result<JsonValue> JsonHelper::parseValue(const std::string& str, size_t& pos) {
	return parseValueInternal(str, pos);
}

Result<JsonValue> JsonHelper::parseObject(const std::string& str, size_t& pos) {
	return parseObjectInternal(str, pos);
}

Result<JsonValue> JsonHelper::parseArray(const std::string& str, size_t& pos) {
	return parseArrayInternal(str, pos);
}

Result<JsonValue> JsonHelper::parseString(const std::string& str, size_t& pos) {
	return parseStringInternal(str, pos);
}

Result<JsonValue> JsonHelper::parseNumber(const std::string& str, size_t& pos) {
	return parseNumberInternal(str, pos);
}

Result<JsonValue> JsonHelper::parseLiteral(const std::string& str, size_t& pos) {
	char c = SysMon::peek(str, pos);
	switch (c) {
	case 't':
		return parseLiteralInternal(str, pos, "true", JsonValue(true));
	case 'f':
		return parseLiteralInternal(str, pos, "false", JsonValue(false));
	case 'n':
		return parseLiteralInternal(str, pos, "null", JsonValue());
	default:
		return Result<JsonValue>(ErrorCode::InvalidArgument, makeErrorContext("Unexpected literal", pos));
	}
}

void JsonHelper::skipWhitespace(const std::string& str, size_t& pos) {
	SysMon::skipWhitespace(str, pos);
}

char JsonHelper::peek(const std::string& str, size_t pos) {
	return SysMon::peek(str, pos);
}

char JsonHelper::next(const std::string& str, size_t& pos) {
	return nextChar(str, pos);
}

bool JsonHelper::match(const std::string& str, size_t& pos, const std::string& expected) {
	if (str.compare(pos, expected.size(), expected) == 0) {
		pos += expected.size();
		return true;
	}
	return false;
}

std::string JsonHelper::unescapeString(const std::string& str) {
	std::string result;
	result.reserve(str.size());
	for (size_t i = 0; i < str.size(); ++i) {
		char c = str[i];
		if (c == '\\' && i + 1 < str.size()) {
			char next = str[++i];
			switch (next) {
			case '"': result.push_back('"'); break;
			case '\\': result.push_back('\\'); break;
			case '/': result.push_back('/'); break;
			case 'b': result.push_back('\b'); break;
			case 'f': result.push_back('\f'); break;
			case 'n': result.push_back('\n'); break;
			case 'r': result.push_back('\r'); break;
			case 't': result.push_back('\t'); break;
			case 'u':
				if (i + 4 < str.size()) {
					uint32_t codePoint = 0;
					for (int j = 0; j < 4; ++j) {
						char ch = str[i + 1 + j];
						codePoint <<= 4;
						if (ch >= '0' && ch <= '9') codePoint += ch - '0';
						else if (ch >= 'a' && ch <= 'f') codePoint += ch - 'a' + 10;
						else if (ch >= 'A' && ch <= 'F') codePoint += ch - 'A' + 10;
						else break;
					}
					i += 4;
					if (codePoint <= 0x7F) {
						result.push_back(static_cast<char>(codePoint));
					} else if (codePoint <= 0x7FF) {
						result.push_back(static_cast<char>(0xC0 | ((codePoint >> 6) & 0x1F)));
						result.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
					} else {
						result.push_back(static_cast<char>(0xE0 | ((codePoint >> 12) & 0x0F)));
						result.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
						result.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
					}
				}
				break;
			default:
				result.push_back(next);
				break;
			}
		} else {
			result.push_back(c);
		}
	}
	return result;
}

uint32_t JsonHelper::parseUnicodeEscape(const std::string& str, size_t pos) {
	if (pos + 4 > str.size()) {
		return 0;
	}
	uint32_t codePoint = 0;
	for (int i = 0; i < 4; ++i) {
		char ch = str[pos + i];
		codePoint <<= 4;
		if (ch >= '0' && ch <= '9') codePoint += ch - '0';
		else if (ch >= 'a' && ch <= 'f') codePoint += ch - 'a' + 10;
		else if (ch >= 'A' && ch <= 'F') codePoint += ch - 'A' + 10;
		else return 0;
	}
	return codePoint;
}

// JsonSchema implementation (minimal placeholder)

JsonSchema::JsonSchema(const JsonSchema& other) {
	rule_ = other.rule_;
	if (other.rule_.items) {
		rule_.items = new JsonSchema(*other.rule_.items);
	}
}

JsonSchema& JsonSchema::operator=(const JsonSchema& other) {
	if (this != &other) {
		delete rule_.items;
		rule_ = other.rule_;
		if (other.rule_.items) {
			rule_.items = new JsonSchema(*other.rule_.items);
		}
	}
	return *this;
}

JsonSchema::~JsonSchema() {
	delete rule_.items;
}

JsonSchema& JsonSchema::items(const JsonSchema& itemSchema) {
	if (!rule_.items) {
		rule_.items = new JsonSchema(itemSchema);
	} else {
		*rule_.items = itemSchema;
	}
	return *this;
}

JsonSchema& JsonSchema::property(const std::string& name, const JsonSchema& schema) {
	rule_.properties[name] = schema;
	return *this;
}

namespace {

bool checkType(JsonSchema::SchemaType type, const JsonValue& value) {
	switch (type) {
	case JsonSchema::SchemaType::Null: return value.isNull();
	case JsonSchema::SchemaType::Boolean: return value.isBool();
	case JsonSchema::SchemaType::Integer: return value.isInt();
	case JsonSchema::SchemaType::Number: return value.isNumber();
	case JsonSchema::SchemaType::String: return value.isString();
	case JsonSchema::SchemaType::Array: return value.isArray();
	case JsonSchema::SchemaType::Object: return value.isObject();
	case JsonSchema::SchemaType::Any: default: return true;
	}
}

} // namespace

bool JsonSchema::validate(const JsonValue& value, std::vector<std::string>& errors) const {
	if (!checkType(rule_.type, value)) {
		errors.emplace_back("Type mismatch");
		return false;
	}

	bool valid = true;
	if (rule_.type == SchemaType::Object) {
		if (!value.isObject()) {
			errors.emplace_back("Expected object value");
			return false;
		}
		for (const auto& [name, propertySchema] : rule_.properties) {
			bool hasKey = value.hasKey(name);
			if (propertySchema.rule_.required && !hasKey) {
				errors.emplace_back("Missing required property: " + name);
				valid = false;
				continue;
			}
			if (hasKey) {
				propertySchema.validate(value[name], errors);
			}
		}
	} else if (rule_.type == SchemaType::Array && rule_.items && value.isArray()) {
		const auto& arr = value.asArray();
		if (arr.size() < rule_.minItems || arr.size() > rule_.maxItems) {
			errors.emplace_back("Array size out of bounds");
			valid = false;
		}
		for (const auto& item : arr) {
			rule_.items->validate(item, errors);
		}
	}

	return valid && errors.empty();
}

bool JsonSchema::validate(const JsonValue& value) const {
	std::vector<std::string> errors;
	return validate(value, errors);
}

JsonValue JsonSchema::applyDefaults(const JsonValue& value) const {
	JsonValue result = value;
	if (rule_.type == SchemaType::Object && result.isObject()) {
		for (const auto& [name, propertySchema] : rule_.properties) {
			if (!result.hasKey(name) && !propertySchema.rule_.defaultValue.isNull()) {
				result[name] = propertySchema.rule_.defaultValue;
			}
		}
	}
	return result;
}

JsonSchema JsonSchema::settingsSchema() {
	return JsonSchema(SchemaType::Object);
}

JsonSchema JsonSchema::metricSampleSchema() {
	return JsonSchema(SchemaType::Object);
}

JsonSchema JsonSchema::processRowSchema() {
	return JsonSchema(SchemaType::Object);
}

} // namespace SysMon
