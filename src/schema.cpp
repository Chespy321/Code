#include "schema.h"
#include "registry.h"
#include <cassert>

namespace thudorm {

// --- Schema helpers ---------------------------------------------------

const std::string &Schema::label() const noexcept { return label_; }

const std::string &Schema::description() const noexcept { return description_; }

SerializedSchema Schema::make_serialized_schema(std::string type) const {
  Value v;
  v["type"] = std::move(type);
  v["label"] = label_;
  v["description"] = description_;
  return SerializedSchema(std::move(v));
}

// --- SerializedSchema -------------------------------------------------

SerializedSchema::SerializedSchema(Value v) : data_(std::move(v)) {}

const Value &SerializedSchema::value() const noexcept { return data_; }

// SchemaNull --------------------------------------------------------------

std::optional<std::string> SchemaNull::validate(const Value &data) const {
  if (!data.is_null()) {
    return std::string("Expected null");
  }
  return std::nullopt;
}

SerializedSchema SchemaNull::fields() const {
  return make_serialized_schema("null");
}

// SchemaBool -------------------------------------------------------------

std::optional<std::string> SchemaBool::validate(const Value &data) const {
  if (!data.is_boolean()) {
    return std::string("Expected boolean");
  }
  return std::nullopt;
}

SerializedSchema SchemaBool::fields() const {
  return make_serialized_schema("boolean");
}

// SchemaNumber -----------------------------------------------------------

std::optional<std::string> SchemaNumber::validate(const Value &data) const {
  if (!data.is_number()) {
    return std::string("Expected number");
  }
  return std::nullopt;
}

SerializedSchema SchemaNumber::fields() const {
  return make_serialized_schema("number");
}

// SchemaString -----------------------------------------------------------

std::optional<std::string> SchemaString::validate(const Value &data) const {
  if (!data.is_string()) {
    return std::string("Expected string");
  }
  return std::nullopt;
}

SerializedSchema SchemaString::fields() const {
  return make_serialized_schema("string");
}

// SchemaArray

SchemaArray::SchemaArray(std::string label, std::string description,
                         std::unique_ptr<Schema> item_schema)
    : Schema(std::move(label), std::move(description)),
      item_schema_(std::move(item_schema)) {}

std::optional<std::string> SchemaArray::validate(const Value &data) const {
  if (!data.is_array()) {
    return std::string("Expected array");
  }
  // Validate each element against the item schema
  for (std::size_t i = 0; i < data.size(); ++i) {
    const auto &elem = data[i];
    if (item_schema_) {
      auto err = item_schema_->validate(elem);
      if (err.has_value()) {
        return std::string("Element ") + std::to_string(i) + ": " + *err;
      }
    }
  }
  return std::nullopt;
}

SerializedSchema SchemaArray::fields() const {
  SerializedSchema schema = make_serialized_schema("array");
  if (item_schema_) {
    SerializedSchema item_fields = item_schema_->fields();
    // Access underlying JSON via friendship
    schema.data_["items"] = item_fields.data_;
  }
  return schema;
}

// SchemaDict

SchemaDict::SchemaDict(
    std::string label, std::string description,
    std::map<std::string, std::unique_ptr<Schema>> properties)
    : Schema(std::move(label), std::move(description)),
      properties_(std::move(properties)) {}

std::optional<std::string> SchemaDict::validate(const Value &data) const {
  if (!data.is_object()) {
    return std::string("Expected object");
  }

  for (const auto &kv : properties_) {
    const auto &key = kv.first;
    const auto &schema = kv.second;
    auto it = data.find(key);
    if (it == data.end()) {
      return std::string("Missing required property: ") + key;
    }
    if (schema) {
      auto err = schema->validate(*it);
      if (err.has_value()) {
        return std::string("Property '") + key + "': " + *err;
      }
    }
  }

  return std::nullopt;
}

SerializedSchema SchemaDict::fields() const {
  SerializedSchema schema = make_serialized_schema("object");
  Value props = Value::object();
  for (const auto &kv : properties_) {
    const auto &key = kv.first;
    const auto &subschema = kv.second;
    if (subschema) {
      SerializedSchema sub = subschema->fields();
      props[key] = sub.data_;
    }
  }
  schema.data_["properties"] = std::move(props);
  return schema;
}

std::unique_ptr<SchemaDict> SchemaDict::make(std::string label,
                                             std::string description) {
  return std::make_unique<SchemaDict>(
      std::move(label), std::move(description),
      std::map<std::string, std::unique_ptr<Schema>>{});
}

// SchemaConstraint

std::optional<std::string> SchemaConstraint::validate(const Value &data) const {
  if (!data.is_object()) {
    return std::string("Expected object for constraint");
  }
  if (!data.contains("constraint_type") ||
      !data["constraint_type"].is_string()) {
    return std::string("Missing or invalid 'constraint_type' field");
  }
  if (!data.contains("value")) {
    return std::string("Missing 'value' field for constraint");
  }
  Registry &registry = Registry::instance();
  auto it = registry.constraint_factories.find(
      data["constraint_type"].get<std::string>());
  if (it == registry.constraint_factories.end()) {
    return std::string("Unknown constraint type: ") +
           data["constraint_type"].get<std::string>();
  }
  return it->second->options_schema().validate(data["value"]);
}

SerializedSchema SchemaConstraint::fields() const {
  return make_serialized_schema("constraint");
}

// SchemaNoEdit

SchemaNoEdit::SchemaNoEdit(std::unique_ptr<Schema> underlying_schema)
    : Schema(underlying_schema->label(), underlying_schema->description()),
      underlying_schema_(std::move(underlying_schema)) {}

std::optional<std::string> SchemaNoEdit::validate(const Value &data) const {
  return underlying_schema_->validate(data);
}

SerializedSchema SchemaNoEdit::fields() const {
  return make_serialized_schema("no_edit");
}

} // namespace thudorm
