#pragma once

#include "common.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <variant>

namespace SysMon {

/**
 * @brief Lightweight JSON parser and generator
 * 
 * This is a minimal JSON implementation focused on performance and simplicity.
 * We avoid external dependencies to keep the application lightweight.
 */
class JsonValue {
public:
    enum class Type {
        Null,
        Boolean,
        Integer,
        Double,
        String,
        Array,
        Object
    };
    
    using Array = std::vector<JsonValue>;
    using Object = std::unordered_map<std::string, JsonValue>;
    using Value = std::variant<std::nullptr_t, bool, int64_t, double, std::string, Array, Object>;
    
private:
    Value value_;
    Type type_;
    
public:
    // Constructors
    JsonValue() : value_(nullptr), type_(Type::Null) {}
    JsonValue(std::nullptr_t) : value_(nullptr), type_(Type::Null) {}
    JsonValue(bool b) : value_(b), type_(Type::Boolean) {}
    JsonValue(int i) : value_(static_cast<int64_t>(i)), type_(Type::Integer) {}
    JsonValue(int64_t i) : value_(i), type_(Type::Integer) {}
    JsonValue(uint32_t u) : value_(static_cast<int64_t>(u)), type_(Type::Integer) {}
    JsonValue(uint64_t u) : value_(static_cast<int64_t>(u)), type_(Type::Integer) {}
    JsonValue(float f) : value_(static_cast<double>(f)), type_(Type::Double) {}
    JsonValue(double d) : value_(d), type_(Type::Double) {}
    JsonValue(const char* s) : value_(std::string(s)), type_(Type::String) {}
    JsonValue(const std::string& s) : value_(s), type_(Type::String) {}
    JsonValue(const Array& a) : value_(a), type_(Type::Array) {}
    JsonValue(const Object& o) : value_(o), type_(Type::Object) {}
    
    // Type checking
    Type getType() const { return type_; }
    bool isNull() const { return type_ == Type::Null; }
    bool isBool() const { return type_ == Type::Boolean; }
    bool isInt() const { return type_ == Type::Integer; }
    bool isDouble() const { return type_ == Type::Double; }
    bool isString() const { return type_ == Type::String; }
    bool isArray() const { return type_ == Type::Array; }
    bool isObject() const { return type_ == Type::Object; }
    bool isNumber() const { return type_ == Type::Integer || type_ == Type::Double; }
    
    // Value accessors
    bool asBool() const;
    int64_t asInt() const;
    double asDouble() const;
    std::string asString() const;
    const Array& asArray() const;
    const Object& asObject() const;
    Array& asArray();
    Object& asObject();
    
    // Convenient accessors with defaults
    bool asBool(bool defaultValue) const;
    int64_t asInt(int64_t defaultValue) const;
    double asDouble(double defaultValue) const;
    std::string asString(const std::string& defaultValue) const;
    
    // Array operations
    size_t size() const;
    JsonValue& operator[](size_t index);
    const JsonValue& operator[](size_t index) const;
    void push_back(const JsonValue& value);
    
    // Object operations
    JsonValue& operator[](const std::string& key);
    const JsonValue& operator[](const std::string& key) const;
    bool hasKey(const std::string& key) const;
    void insert(const std::string& key, const JsonValue& value);
    
    // Serialization
    std::string toString(bool pretty = false, int indent = 0) const;
    
    // Static parsing method
    static Result<JsonValue> parse(const std::string& jsonStr);
    
private:
    std::string escapeString(const std::string& str) const;
    std::string addIndent(int level) const;
};

/**
 * @brief JSON utility functions for common operations
 */
class JsonHelper {
public:
    // Parsing utilities
    static Result<JsonValue> parseFile(const std::string& filePath);
    static bool writeFile(const std::string& filePath, const JsonValue& json, bool pretty = true);
    
    // Validation utilities
    static bool validateSchema(const JsonValue& json, const JsonValue& schema);
    static std::vector<std::string> getValidationErrors(const JsonValue& json, const JsonValue& schema);
    
    // Conversion utilities
    static JsonValue fromMetricSample(const MetricSample& sample);
    static Result<MetricSample> toMetricSample(const JsonValue& json);
    
    static JsonValue fromProcessRow(const ProcessRow& process);
    static Result<ProcessRow> toProcessRow(const JsonValue& json);
    
    static JsonValue fromSettings(const Settings& settings);
    static Result<Settings> toSettings(const JsonValue& json);
    
    // Array helpers
    static JsonValue createArray();
    static JsonValue createObject();
    
    // Type conversion helpers
    static std::string timestampToString(const std::chrono::system_clock::time_point& tp);
    static std::chrono::system_clock::time_point timestampFromString(const std::string& str);
    
    // Error handling
    static std::string getParseErrorString(const std::string& error, size_t position);
    
private:
    // Internal parsing helpers
    static Result<JsonValue> parseValue(const std::string& str, size_t& pos);
    static Result<JsonValue> parseObject(const std::string& str, size_t& pos);
    static Result<JsonValue> parseArray(const std::string& str, size_t& pos);
    static Result<JsonValue> parseString(const std::string& str, size_t& pos);
    static Result<JsonValue> parseNumber(const std::string& str, size_t& pos);
    static Result<JsonValue> parseLiteral(const std::string& str, size_t& pos);
    
    static void skipWhitespace(const std::string& str, size_t& pos);
    static char peek(const std::string& str, size_t pos);
    static char next(const std::string& str, size_t& pos);
    static bool match(const std::string& str, size_t& pos, const std::string& expected);
    
    // String utilities
    static std::string unescapeString(const std::string& str);
    static uint32_t parseUnicodeEscape(const std::string& str, size_t pos);
};

/**
 * @brief JSON schema validator for settings validation
 */
class JsonSchema {
public:
    enum class SchemaType {
        Null,
        Boolean,
        Integer,
        Number,
        String,
        Array,
        Object,
        Any
    };
    
    struct SchemaRule {
        SchemaType type = SchemaType::Any;
        bool required = false;
        JsonValue defaultValue;
        JsonValue minimum;
        JsonValue maximum;
        std::vector<JsonValue> enumValues;
        std::string pattern;
        
        // For arrays
        JsonSchema* items = nullptr;
        size_t minItems = 0;
        size_t maxItems = SIZE_MAX;
        
        // For objects
        std::unordered_map<std::string, JsonSchema> properties;
        bool additionalProperties = true;
    };
    
private:
    SchemaRule rule_;
    
public:
    JsonSchema() = default;
    explicit JsonSchema(SchemaType type) { rule_.type = type; }
    JsonSchema(const JsonSchema& other);
    JsonSchema& operator=(const JsonSchema& other);
    ~JsonSchema();
    
    // Builder methods
    JsonSchema& type(SchemaType t) { rule_.type = t; return *this; }
    JsonSchema& required(bool r = true) { rule_.required = r; return *this; }
    JsonSchema& defaultValue(const JsonValue& value) { rule_.defaultValue = value; return *this; }
    JsonSchema& minimum(const JsonValue& min) { rule_.minimum = min; return *this; }
    JsonSchema& maximum(const JsonValue& max) { rule_.maximum = max; return *this; }
    JsonSchema& enumValues(const std::vector<JsonValue>& values) { rule_.enumValues = values; return *this; }
    JsonSchema& pattern(const std::string& regex) { rule_.pattern = regex; return *this; }
    
    // Array schema
    JsonSchema& items(const JsonSchema& itemSchema);
    JsonSchema& minItems(size_t min) { rule_.minItems = min; return *this; }
    JsonSchema& maxItems(size_t max) { rule_.maxItems = max; return *this; }
    
    // Object schema
    JsonSchema& property(const std::string& name, const JsonSchema& schema);
    JsonSchema& additionalProperties(bool allowed) { rule_.additionalProperties = allowed; return *this; }
    
    // Validation
    bool validate(const JsonValue& value, std::vector<std::string>& errors) const;
    bool validate(const JsonValue& value) const;
    
    // Apply defaults
    JsonValue applyDefaults(const JsonValue& value) const;
    
    // Predefined schemas
    static JsonSchema settingsSchema();
    static JsonSchema metricSampleSchema();
    static JsonSchema processRowSchema();
};

} // namespace SysMon