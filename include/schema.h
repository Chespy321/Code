#pragma once

#include "constraint.h"
#include "serialize.h"
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace thudorm {

// STUDENTS MUST NOT MODIFY THIS FILE.

class SerializedSchema;

// You should derive your schema classes from this base class.
class Schema {
public:
  Schema(std::string label, std::string description)
      : label_(std::move(label)), description_(std::move(description)) {}
  virtual ~Schema() = default;

  /**
   * @brief Validates the given JSON data against this schema.
   *
   * @param data The JSON data to validate.
   * @return std::optional<std::string> An error message if validation fails,
   *         or std::nullopt if validation succeeds.
   */
  virtual std::optional<std::string> validate(const Value &data) const = 0;

  /**
   * @brief Returns the fields of the schema that need to be filled in.
   * For your own schema classes, implement this method using
   * fields() of the standard schema types.
   *
   * @return SerializedSchema The fields of the schema.
   */
  virtual SerializedSchema fields() const = 0;

  const std::string &label() const noexcept;
  const std::string &description() const noexcept;

private:
  std::string label_;
  std::string description_;

  SerializedSchema make_serialized_schema(std::string) const;

  // Only JSON schema classes can create SerializedSchema instances.
  // Allow schema implementations and the SerializedSchema wrapper to
  // access metadata needed for serialization without exposing it in
  // the public interface or via protected methods that affect
  // non-standard subclasses.
  friend class SerializedSchema;
  friend class SchemaNull;
  friend class SchemaBool;
  friend class SchemaNumber;
  friend class SchemaString;
  friend class SchemaArray;
  friend class SchemaDict;
  friend class SchemaConstraint;
  friend class SchemaNoEdit;
};

// This schema is useful when no data is expected.
class SchemaNull : public Schema {
public:
  using Schema::Schema;
  std::optional<std::string> validate(const Value &data) const override;
  SerializedSchema fields() const override;
};

class SchemaBool : public Schema {
public:
  using Schema::Schema;
  std::optional<std::string> validate(const Value &data) const override;
  SerializedSchema fields() const override;
};

class SchemaNumber : public Schema {
public:
  using Schema::Schema;
  std::optional<std::string> validate(const Value &data) const override;
  SerializedSchema fields() const override;
};

class SchemaString : public Schema {
public:
  using Schema::Schema;
  std::optional<std::string> validate(const Value &data) const override;
  SerializedSchema fields() const override;
};

class SchemaArray : public Schema {
public:
  SchemaArray(std::string label, std::string description,
              std::unique_ptr<Schema> item_schema);

  std::optional<std::string> validate(const Value &data) const override;
  SerializedSchema fields() const override;

private:
  std::unique_ptr<Schema> item_schema_;
};

class SchemaDict : public Schema {
public:
  SchemaDict(std::string label, std::string description,
             std::map<std::string, std::unique_ptr<Schema>> properties);
  std::optional<std::string> validate(const Value &data) const override;
  SerializedSchema fields() const override;

  static std::unique_ptr<SchemaDict> make(std::string label,
                                          std::string description);
  template <typename... Args>
  static std::unique_ptr<SchemaDict>
  make(std::string label, std::string description, std::string key,
       std::unique_ptr<Schema> schema, Args &&...args) {
    auto ptr = make(std::move(label), std::move(description),
                    std::forward<Args>(args)...);
    auto [it, inserted] =
        ptr->properties_.emplace(std::move(key), std::move(schema));
    if (!inserted) {
      throw std::runtime_error(
          "Duplicate property key in SchemaDict constructor");
    }
    return ptr;
  }

private:
  std::map<std::string, std::unique_ptr<Schema>> properties_;
};

// Allow another constraint to be embedded.
// Useful for composite constraints like time-windowed constraints.
class SchemaConstraint : public Schema {
public:
  using Schema::Schema;
  std::optional<std::string> validate(const Value &data) const override;
  SerializedSchema fields() const override;
};

// Schema that disallows any edits to the underlying constraint.
// Useful for constraints that might be too large or complex to be
// meaningfully edited via the web editor.
class SchemaNoEdit : public Schema {
public:
  SchemaNoEdit(std::unique_ptr<Schema> underlying_schema);
  std::optional<std::string> validate(const Value &data) const override;
  SerializedSchema fields() const override;

private:
  std::map<std::string, std::unique_ptr<Schema>> properties_;
  std::unique_ptr<Schema> underlying_schema_;
};

class SerializedSchema {
public:
  // Access the serialized JSON representation of this schema
  const Value &value() const noexcept;

private:
  SerializedSchema(Value);
  friend SerializedSchema Schema::make_serialized_schema(std::string) const;

  Value data_;

  friend SerializedSchema SchemaArray::fields() const;
  friend SerializedSchema SchemaDict::fields() const;
  friend SerializedSchema SchemaConstraint::fields() const;
  friend SerializedSchema SchemaNoEdit::fields() const;
};

} // namespace thudorm
