////////////////////////////////////////////////////////////////////////////////
// CppSQLite3 - A C++ wrapper around the SQLite3 embedded database library.
//
// Copyright (c) 2004..2007 Rob Groves. All Rights Reserved.
// rob.groves@btinternet.com
//
// Permission to use, copy, modify, and distribute this software and its
// documentation for any purpose, without fee, and without a written
// agreement, is hereby granted, provided that the above copyright notice,
// this paragraph and the following two paragraphs appear in all copies,
// modifications, and distributions.
//
// IN NO EVENT SHALL THE AUTHOR BE LIABLE TO ANY PARTY FOR DIRECT,
// INDIRECT, SPECIAL, INCIDENTAL, OR CONSEQUENTIAL DAMAGES, INCLUDING LOST
// PROFITS, ARISING OUT OF THE USE OF THIS SOFTWARE AND ITS DOCUMENTATION,
// EVEN IF THE AUTHOR HAS BEEN ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
//
// THE AUTHOR SPECIFICALLY DISCLAIMS ANY WARRANTIES, INCLUDING, BUT NOT
// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
// PARTICULAR PURPOSE. THE SOFTWARE AND ACCOMPANYING DOCUMENTATION, IF
// ANY, PROVIDED HEREUNDER IS PROVIDED "AS IS". THE AUTHOR HAS NO OBLIGATION
// TO PROVIDE MAINTENANCE, SUPPORT, UPDATES, ENHANCEMENTS, OR MODIFICATIONS.
//
// V3.0     03/08/2004  -Initial Version for sqlite3
//
// V3.1     16/09/2004  -Implemented getXXXXField using sqlite3 functions
//                      -Added CppSQLiteDB3::tableExists()
//
// V3.2     01/07/2005  -Fixed execScalar to handle a NULL result
//          12/07/2007  -Added CppSQLiteDB::IsAutoCommitOn()
//                      -Added int64 functions to CppSQLite3Query -Added Name
//                      based parameter binding to CppSQLite3Statement.
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include <inttypes.h>
#include <cstdio>
#include <cstring>
#define SQLITE_INT64_TYPE int64_t
#define SQLITE_UINT64_TYPE uint64_t
#include <sqlite3.h>

#include <string>
#include <type_traits>

namespace capitalbe_app {

inline constexpr int cppsqlite_error = 1000;

// An argument that SQLite's printf takes: a number or a C string.
template <typename T>
concept sql_format_argument =
    std::is_arithmetic_v<T> || std::is_same_v<T, const char*> ||
    std::is_same_v<T, char*>;

class CppSQLite3Exception {
 public:
  // Frees err_mess with sqlite3_free() if delete_msg: SQLite's own messages.
  CppSQLite3Exception(int err_code, const char* err_mess,
                      bool delete_msg = true);

  [[nodiscard]] int error_code() const { return err_code_; }

  [[nodiscard]] const char* error_message() const { return err_mess_.c_str(); }

  static const char* error_code_as_string(int err_code);

 private:
  int err_code_;
  std::string err_mess_;
};

class CppSQLite3Buffer {
 public:
  CppSQLite3Buffer();

  ~CppSQLite3Buffer();
  CppSQLite3Buffer(const CppSQLite3Buffer&) = delete;
  CppSQLite3Buffer(CppSQLite3Buffer&&) = delete;
  CppSQLite3Buffer& operator=(const CppSQLite3Buffer&) = delete;
  CppSQLite3Buffer& operator=(CppSQLite3Buffer&&) = delete;

  // sqlite3_mprintf(): printf with SQLite's conversions %q and %Q, which
  // quote a string for SQL.
  template <sql_format_argument... Args>
  const char* format(const char* format, Args... args) {
    clear();
    // The C API of SQLite is variadic; Args admits only what it can take.
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg)
    buf_ = sqlite3_mprintf(format, args...);
    return buf_;
  }

  operator const char*() { return buf_; }

  void clear();

 private:
  char* buf_{nullptr};
};

class CppSQLite3Binary {
 public:
  CppSQLite3Binary();

  ~CppSQLite3Binary();
  CppSQLite3Binary(const CppSQLite3Binary&) = delete;
  CppSQLite3Binary(CppSQLite3Binary&&) = delete;
  CppSQLite3Binary& operator=(const CppSQLite3Binary&) = delete;
  CppSQLite3Binary& operator=(CppSQLite3Binary&&) = delete;

  void set_binary(const unsigned char* buf, int len);
  void set_encoded(const unsigned char* buf);

  const unsigned char* get_encoded();
  const unsigned char* get_binary();

  int get_binary_length();

  unsigned char* alloc_buffer(int len);

  void clear();

 private:
  unsigned char* buf_{nullptr};
  int binary_len_{0};
  int buffer_len_{0};
  int encoded_len_{0};
  bool encoded_{false};
};

class CppSQLite3Query {
 public:
  CppSQLite3Query();

  CppSQLite3Query(sqlite3* db, sqlite3_stmt* vm, bool eof, bool own_vm = true);

  // Only one object owns the statement: moving hands it on.
  CppSQLite3Query(const CppSQLite3Query&) = delete;
  CppSQLite3Query(CppSQLite3Query&& query) noexcept;
  CppSQLite3Query& operator=(const CppSQLite3Query&) = delete;
  CppSQLite3Query& operator=(CppSQLite3Query&& query) noexcept;
  ~CppSQLite3Query();

  int num_fields();

  int field_index(const char* field);
  const char* field_name(int col);

  const char* field_decl_type(int col);
  int field_data_type(int col);

  const char* field_value(int field);
  const char* field_value(const char* field);

  int get_int_field(int field, int null_value = 0);
  int get_int_field(const char* field, int null_value = 0);

  sqlite_int64 get_int64_field(int field, sqlite_int64 null_value = 0);
  sqlite_int64 get_int64_field(const char* field, sqlite_int64 null_value = 0);

  double get_float_field(int field, double f_null_value = 0.0);
  double get_float_field(const char* field, double f_null_value = 0.0);

  const char* get_string_field(int field, const char* null_value = "");
  const char* get_string_field(const char* field, const char* null_value = "");

  const unsigned char* get_blob_field(int field, int& len);
  const unsigned char* get_blob_field(const char* field, int& len);

  bool field_is_null(int field);
  bool field_is_null(const char* field);

  bool eof();

  void next_row();

  void finalize();

 private:
  void check_vm();

  sqlite3* db_{};
  sqlite3_stmt* vm_;
  bool eof_;
  int cols_;
  bool own_vm_;
};

class CppSQLite3Table {
 public:
  CppSQLite3Table();

  CppSQLite3Table(char** results, int rows, int cols);

  // Only one object owns the results: moving hands them on.
  CppSQLite3Table(const CppSQLite3Table&) = delete;
  CppSQLite3Table(CppSQLite3Table&& table) noexcept;
  CppSQLite3Table& operator=(const CppSQLite3Table&) = delete;
  CppSQLite3Table& operator=(CppSQLite3Table&& table) noexcept;
  ~CppSQLite3Table();

  int num_fields();

  int num_rows();

  const char* field_name(int col);

  const char* field_value(int field);
  const char* field_value(const char* field);

  int get_int_field(int field, int null_value = 0);
  int get_int_field(const char* field, int null_value = 0);

  double get_float_field(int field, double f_null_value = 0.0);
  double get_float_field(const char* field, double f_null_value = 0.0);

  const char* get_string_field(int field, const char* null_value = "");
  const char* get_string_field(const char* field, const char* null_value = "");

  bool field_is_null(int field);
  bool field_is_null(const char* field);

  void set_row(int row);

  void finalize();

 private:
  void check_results();

  int cols_;
  int rows_;
  int current_row_;
  char** results_;
};

class CppSQLite3Statement {
 public:
  CppSQLite3Statement();

  CppSQLite3Statement(sqlite3* db, sqlite3_stmt* vm);

  // Only one object owns the statement: moving hands it on.
  CppSQLite3Statement(const CppSQLite3Statement&) = delete;
  CppSQLite3Statement(CppSQLite3Statement&& statement) noexcept;
  CppSQLite3Statement& operator=(const CppSQLite3Statement&) = delete;
  CppSQLite3Statement& operator=(CppSQLite3Statement&& statement) noexcept;
  ~CppSQLite3Statement();

  int exec_dml();

  CppSQLite3Query exec_query();

  void bind(int param, const char* value);
  void bind(int param, int value);
  void bind(int param, double value);
  void bind(int param, const unsigned char* blob_value, int len);
  void bind_null(int param);

  int bind_parameter_index(const char* param);
  void bind(const char* param, const char* value);
  void bind(const char* param, int value);
  void bind(const char* param, double value);
  void bind(const char* param, const unsigned char* blob_value, int len);
  void bind_null(const char* param);

  void reset();

  void finalize();

 private:
  void check_db();
  void check_vm();

  sqlite3* db_;
  sqlite3_stmt* vm_;
};

class CppSQLite3DB {
 public:
  CppSQLite3DB();

  CppSQLite3DB(const CppSQLite3DB&) = delete;
  CppSQLite3DB(CppSQLite3DB&&) = delete;
  CppSQLite3DB& operator=(const CppSQLite3DB&) = delete;
  CppSQLite3DB& operator=(CppSQLite3DB&&) = delete;
  ~CppSQLite3DB();

  void open(const char* file);

  void close();

  bool table_exists(const char* table);

  int exec_dml(const char* sql);

  CppSQLite3Query exec_query(const char* sql);

  int exec_scalar(const char* sql, int null_value = 0);

  CppSQLite3Table get_table(const char* sql);

  CppSQLite3Statement compile_statement(const char* sql);

  sqlite_int64 last_row_id();

  void interrupt() { sqlite3_interrupt(db_); }

  void set_busy_timeout(int millisecs);

  static const char* sq_lite_version() { return SQLITE_VERSION; }

  static const char* sq_lite_header_version() { return SQLITE_VERSION; }

  static const char* sq_lite_library_version() { return sqlite3_libversion(); }

  static int sq_lite_library_version_number() {
    return sqlite3_libversion_number();
  }

  bool is_auto_commit_on();

 private:
  sqlite3_stmt* compile(const char* sql);

  void check_db();

  sqlite3* db_{nullptr};
  int busy_timeout_ms_{60000};
};

}  // namespace capitalbe_app
