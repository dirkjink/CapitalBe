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
//          12/07/2007  -Added int64 functions to CppSQLite3Query
//                      -Throw exception from CppSQLite3DB::close() if error
//                      -Trap above exception in CppSQLite3DB::~CppSQLite3DB()
//                      -Fix to CppSQLite3DB::compile() as provided by Dave
//                      Rollins. -sqlite3_prepare replaced with
//                      sqlite3_prepare_v2 -Added Name based parameter binding
//                      to CppSQLite3Statement.
////////////////////////////////////////////////////////////////////////////////
#include <capitalbe/cpp_sqlite3.hpp>
#include <cstdlib>

namespace capitalbe_app {

// Named constant for passing to CppSQLite3Exception when passing it a string
// that cannot be deleted.
static const bool dont_delete_msg = false;

////////////////////////////////////////////////////////////////////////////////
// Prototypes for SQLite functions not included in SQLite DLL, but copied below
// from SQLite encode.c
////////////////////////////////////////////////////////////////////////////////
int sqlite3_encode_binary(const unsigned char* in, int n, unsigned char* out);
int sqlite3_decode_binary(const unsigned char* in, unsigned char* out);

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////

CppSQLite3Exception::CppSQLite3Exception(const int err_code,
                                         const char* err_mess,
                                         bool delete_msg /*=true*/)
    : err_code_(err_code),
      err_mess_(sqlite3_mprintf("%s[%d]: %s", error_code_as_string(err_code),
                                err_code,
                                (err_mess != nullptr) ? err_mess : "")) {
  if (delete_msg && (err_mess != nullptr)) {
    sqlite3_free(const_cast<char*>(err_mess));
  }
}

CppSQLite3Exception::CppSQLite3Exception(const CppSQLite3Exception& e)
    : err_code_(e.err_code_) {
  if (e.err_mess_ != nullptr) {
    err_mess_ = sqlite3_mprintf("%s", e.err_mess_);
  }
}

const char* CppSQLite3Exception::error_code_as_string(int err_code) {
  switch (err_code) {
    case SQLITE_OK:
      return "SQLITE_OK";
    case SQLITE_ERROR:
      return "SQLITE_ERROR";
    case SQLITE_INTERNAL:
      return "SQLITE_INTERNAL";
    case SQLITE_PERM:
      return "SQLITE_PERM";
    case SQLITE_ABORT:
      return "SQLITE_ABORT";
    case SQLITE_BUSY:
      return "SQLITE_BUSY";
    case SQLITE_LOCKED:
      return "SQLITE_LOCKED";
    case SQLITE_NOMEM:
      return "SQLITE_NOMEM";
    case SQLITE_READONLY:
      return "SQLITE_READONLY";
    case SQLITE_INTERRUPT:
      return "SQLITE_INTERRUPT";
    case SQLITE_IOERR:
      return "SQLITE_IOERR";
    case SQLITE_CORRUPT:
      return "SQLITE_CORRUPT";
    case SQLITE_NOTFOUND:
      return "SQLITE_NOTFOUND";
    case SQLITE_FULL:
      return "SQLITE_FULL";
    case SQLITE_CANTOPEN:
      return "SQLITE_CANTOPEN";
    case SQLITE_PROTOCOL:
      return "SQLITE_PROTOCOL";
    case SQLITE_EMPTY:
      return "SQLITE_EMPTY";
    case SQLITE_SCHEMA:
      return "SQLITE_SCHEMA";
    case SQLITE_TOOBIG:
      return "SQLITE_TOOBIG";
    case SQLITE_CONSTRAINT:
      return "SQLITE_CONSTRAINT";
    case SQLITE_MISMATCH:
      return "SQLITE_MISMATCH";
    case SQLITE_MISUSE:
      return "SQLITE_MISUSE";
    case SQLITE_NOLFS:
      return "SQLITE_NOLFS";
    case SQLITE_AUTH:
      return "SQLITE_AUTH";
    case SQLITE_FORMAT:
      return "SQLITE_FORMAT";
    case SQLITE_RANGE:
      return "SQLITE_RANGE";
    case SQLITE_ROW:
      return "SQLITE_ROW";
    case SQLITE_DONE:
      return "SQLITE_DONE";
    case cppsqlite_error:
      return "CPPSQLITE_ERROR";
    default:
      return "UNKNOWN_ERROR";
  }
}

CppSQLite3Exception::~CppSQLite3Exception() {
  if (err_mess_ != nullptr) {
    sqlite3_free(err_mess_);
    err_mess_ = nullptr;
  }
}

////////////////////////////////////////////////////////////////////////////////

CppSQLite3Buffer::CppSQLite3Buffer() = default;

CppSQLite3Buffer::~CppSQLite3Buffer() { clear(); }

void CppSQLite3Buffer::clear() {
  if (buf_ != nullptr) {
    sqlite3_free(buf_);
    buf_ = nullptr;
  }
}

const char* CppSQLite3Buffer::format(const char* format, ...) {
  clear();
  va_list va;
  va_start(va, format);
  buf_ = sqlite3_vmprintf(format, va);
  va_end(va);
  return buf_;
}

////////////////////////////////////////////////////////////////////////////////

CppSQLite3Binary::CppSQLite3Binary()

    = default;

CppSQLite3Binary::~CppSQLite3Binary() { clear(); }

void CppSQLite3Binary::set_binary(const unsigned char* buf, int len) {
  buf_ = alloc_buffer(len);
  memcpy(buf_, buf, static_cast<size_t>(len));
}

void CppSQLite3Binary::set_encoded(const unsigned char* buf) {
  clear();

  encoded_len_ = static_cast<int>(strlen((const char*)buf));
  buffer_len_ = encoded_len_ + 1;  // Allow for NULL terminator

  buf_ = (unsigned char*)malloc(static_cast<size_t>(buffer_len_));

  if (buf_ == nullptr) {
    throw CppSQLite3Exception(cppsqlite_error, "Cannot allocate memory",
                              dont_delete_msg);
  }

  memcpy(buf_, buf, static_cast<size_t>(buffer_len_));
  encoded_ = true;
}

const unsigned char* CppSQLite3Binary::get_encoded() {
  if (!encoded_) {
    auto* ptmp = (unsigned char*)malloc(static_cast<size_t>(binary_len_));
    memcpy(ptmp, buf_, static_cast<size_t>(binary_len_));
    encoded_len_ = sqlite3_encode_binary(ptmp, binary_len_, buf_);
    free(ptmp);
    encoded_ = true;
  }

  return buf_;
}

const unsigned char* CppSQLite3Binary::get_binary() {
  if (encoded_) {
    // in/out buffers can be the same
    binary_len_ = sqlite3_decode_binary(buf_, buf_);

    if (binary_len_ == -1) {
      throw CppSQLite3Exception(cppsqlite_error, "Cannot decode binary",
                                dont_delete_msg);
    }

    encoded_ = false;
  }

  return buf_;
}

int CppSQLite3Binary::get_binary_length() {
  get_binary();
  return binary_len_;
}

unsigned char* CppSQLite3Binary::alloc_buffer(int len) {
  clear();

  // Allow extra space for encoded binary as per comments in
  // SQLite encode.c See bottom of this file for implementation
  // of SQLite functions use 3 instead of 2 just to be sure ;-)
  binary_len_ = len;
  buffer_len_ = 3 + (257 * len) / 254;

  buf_ = (unsigned char*)malloc(static_cast<size_t>(buffer_len_));

  if (buf_ == nullptr) {
    throw CppSQLite3Exception(cppsqlite_error, "Cannot allocate memory",
                              dont_delete_msg);
  }

  encoded_ = false;

  return buf_;
}

void CppSQLite3Binary::clear() {
  if (buf_ != nullptr) {
    binary_len_ = 0;
    buffer_len_ = 0;
    free(buf_);
    buf_ = nullptr;
  }
}

////////////////////////////////////////////////////////////////////////////////

CppSQLite3Query::CppSQLite3Query()
    : vm_(nullptr), eof_(true), cols_(0), own_vm_(false) {}

CppSQLite3Query::CppSQLite3Query(const CppSQLite3Query& query)
    : vm_(query.vm_),
      eof_(query.eof_),
      cols_(query.cols_),
      own_vm_(query.own_vm_) {
  // Only one object can own the VM
  const_cast<CppSQLite3Query&>(query).vm_ = nullptr;
}

CppSQLite3Query::CppSQLite3Query(sqlite3* db, sqlite3_stmt* vm, bool eof,
                                 bool own_vm /*=true*/)
    : db_(db),
      vm_(vm),
      eof_(eof),
      cols_(sqlite3_column_count(vm_)),
      own_vm_(own_vm) {}

CppSQLite3Query::~CppSQLite3Query() {
  try {
    finalize();
    // A destructor must not throw.
    // NOLINTNEXTLINE(bugprone-empty-catch)
  } catch (...) {
  }
}

CppSQLite3Query& CppSQLite3Query::operator=(const CppSQLite3Query& query) {
  // NewGUI port: self-assignment finalized the statement and lost it
  if (this == &query) {
    return *this;
  }
  try {
    finalize();
    // The old statement is given up either way.
    // NOLINTNEXTLINE(bugprone-empty-catch)
  } catch (...) {
  }
  vm_ = query.vm_;
  // Only one object can own the VM
  const_cast<CppSQLite3Query&>(query).vm_ = nullptr;
  eof_ = query.eof_;
  cols_ = query.cols_;
  own_vm_ = query.own_vm_;
  return *this;
}

int CppSQLite3Query::num_fields() {
  check_vm();
  return cols_;
}

const char* CppSQLite3Query::field_value(int field) {
  check_vm();

  if (field < 0 || field > cols_ - 1) {
    throw CppSQLite3Exception(cppsqlite_error, "Invalid field index requested",
                              dont_delete_msg);
  }

  return (const char*)sqlite3_column_text(vm_, field);
}

const char* CppSQLite3Query::field_value(const char* field) {
  const int field_number = field_index(field);
  return (const char*)sqlite3_column_text(vm_, field_number);
}

int CppSQLite3Query::get_int_field(int field, int null_value /*=0*/) {
  if (field_data_type(field) == SQLITE_NULL) {
    return null_value;
  }
  return sqlite3_column_int(vm_, field);
}

int CppSQLite3Query::get_int_field(const char* field, int null_value /*=0*/) {
  const int field_number = field_index(field);
  return get_int_field(field_number, null_value);
}

sqlite_int64 CppSQLite3Query::get_int64_field(int field,
                                              sqlite_int64 null_value /*=0*/) {
  if (field_data_type(field) == SQLITE_NULL) {
    return null_value;
  }
  return sqlite3_column_int64(vm_, field);
}

sqlite_int64 CppSQLite3Query::get_int64_field(const char* field,
                                              sqlite_int64 null_value /*=0*/) {
  const int field_number = field_index(field);
  return get_int64_field(field_number, null_value);
}

double CppSQLite3Query::get_float_field(int field,
                                        double f_null_value /*=0.0*/) {
  if (field_data_type(field) == SQLITE_NULL) {
    return f_null_value;
  }
  return sqlite3_column_double(vm_, field);
}

double CppSQLite3Query::get_float_field(const char* field,
                                        double f_null_value /*=0.0*/) {
  const int field_number = field_index(field);
  return get_float_field(field_number, f_null_value);
}

const char* CppSQLite3Query::get_string_field(int field,
                                              const char* null_value /*=""*/) {
  if (field_data_type(field) == SQLITE_NULL) {
    return null_value;
  }
  return (const char*)sqlite3_column_text(vm_, field);
}

const char* CppSQLite3Query::get_string_field(const char* field,
                                              const char* null_value /*=""*/) {
  const int field_number = field_index(field);
  return get_string_field(field_number, null_value);
}

const unsigned char* CppSQLite3Query::get_blob_field(int field, int& len) {
  check_vm();

  if (field < 0 || field > cols_ - 1) {
    throw CppSQLite3Exception(cppsqlite_error, "Invalid field index requested",
                              dont_delete_msg);
  }

  len = sqlite3_column_bytes(vm_, field);
  return (const unsigned char*)sqlite3_column_blob(vm_, field);
}

const unsigned char* CppSQLite3Query::get_blob_field(const char* field,
                                                     int& len) {
  const int field_number = field_index(field);
  return get_blob_field(field_number, len);
}

bool CppSQLite3Query::field_is_null(int field) {
  return (field_data_type(field) == SQLITE_NULL);
}

bool CppSQLite3Query::field_is_null(const char* field) {
  const int field_number = field_index(field);
  return (field_data_type(field_number) == SQLITE_NULL);
}

int CppSQLite3Query::field_index(const char* field) {
  check_vm();

  if (field != nullptr) {
    for (int field_number = 0; field_number < cols_; field_number++) {
      const char* temp = sqlite3_column_name(vm_, field_number);

      if (strcmp(field, temp) == 0) {
        return field_number;
      }
    }
  }

  throw CppSQLite3Exception(cppsqlite_error, "Invalid field name requested",
                            dont_delete_msg);
}

const char* CppSQLite3Query::field_name(int col) {
  check_vm();

  if (col < 0 || col > cols_ - 1) {
    throw CppSQLite3Exception(cppsqlite_error, "Invalid field index requested",
                              dont_delete_msg);
  }

  return sqlite3_column_name(vm_, col);
}

const char* CppSQLite3Query::field_decl_type(int col) {
  check_vm();

  if (col < 0 || col > cols_ - 1) {
    throw CppSQLite3Exception(cppsqlite_error, "Invalid field index requested",
                              dont_delete_msg);
  }

  return sqlite3_column_decltype(vm_, col);
}

int CppSQLite3Query::field_data_type(int col) {
  // NewGUI port: an empty query (see eof()) has only NULL fields
  if (vm_ == nullptr) {
    return SQLITE_NULL;
  }
  check_vm();

  if (col < 0 || col > cols_ - 1) {
    throw CppSQLite3Exception(cppsqlite_error, "Invalid field index requested",
                              dont_delete_msg);
  }

  return sqlite3_column_type(vm_, col);
}

bool CppSQLite3Query::eof() {
  // NewGUI port: an empty query, which Database::db_query() returns after a
  // database error (reported through show_bug()), is an empty result: the
  // callers' loops end instead of throwing, which nothing caught and which
  // ended the application (found by database.fuzz.cpp)
  if (vm_ == nullptr) {
    return true;
  }
  return eof_;
}

void CppSQLite3Query::next_row() {
  // NewGUI port: no rows in an empty query, see eof()
  if (vm_ == nullptr) {
    return;
  }
  check_vm();

  int ret = sqlite3_step(vm_);

  if (ret == SQLITE_DONE) {
    // no rows
    eof_ = true;
  } else if (ret == SQLITE_ROW) {
    // more rows, nothing to do
  } else {
    ret = sqlite3_finalize(vm_);
    vm_ = nullptr;
    const char* error = sqlite3_errmsg(db_);
    throw CppSQLite3Exception(ret, (char*)error, dont_delete_msg);
  }
}

void CppSQLite3Query::finalize() {
  if ((vm_ != nullptr) && own_vm_) {
    const int ret = sqlite3_finalize(vm_);
    vm_ = nullptr;
    if (ret != SQLITE_OK) {
      const char* error = sqlite3_errmsg(db_);
      throw CppSQLite3Exception(ret, (char*)error, dont_delete_msg);
    }
  }
}

void CppSQLite3Query::check_vm() {
  if (vm_ == nullptr) {
    throw CppSQLite3Exception(cppsqlite_error, "Null Virtual Machine pointer",
                              dont_delete_msg);
  }
}

////////////////////////////////////////////////////////////////////////////////

CppSQLite3Table::CppSQLite3Table()
    : cols_(0), rows_(0), current_row_(0), results_(nullptr) {}

CppSQLite3Table::CppSQLite3Table(const CppSQLite3Table& table)
    : cols_(table.cols_),
      rows_(table.rows_),
      current_row_(table.current_row_),
      results_(table.results_) {
  // Only one object can own the results
  const_cast<CppSQLite3Table&>(table).results_ = nullptr;
}

CppSQLite3Table::CppSQLite3Table(char** results, int rows, int cols)
    : cols_(cols), rows_(rows), current_row_(0), results_(results) {}

CppSQLite3Table::~CppSQLite3Table() {
  try {
    finalize();
    // A destructor must not throw.
    // NOLINTNEXTLINE(bugprone-empty-catch)
  } catch (...) {
  }
}

CppSQLite3Table& CppSQLite3Table::operator=(const CppSQLite3Table& table) {
  // NewGUI port: self-assignment freed the results and lost them
  if (this == &table) {
    return *this;
  }
  try {
    finalize();
    // The old results are given up either way.
    // NOLINTNEXTLINE(bugprone-empty-catch)
  } catch (...) {
  }
  results_ = table.results_;
  // Only one object can own the results
  const_cast<CppSQLite3Table&>(table).results_ = nullptr;
  rows_ = table.rows_;
  cols_ = table.cols_;
  current_row_ = table.current_row_;
  return *this;
}

void CppSQLite3Table::finalize() {
  if (results_ != nullptr) {
    sqlite3_free_table(results_);
    results_ = nullptr;
  }
}

int CppSQLite3Table::num_fields() {
  check_results();
  return cols_;
}

int CppSQLite3Table::num_rows() {
  check_results();
  return rows_;
}

const char* CppSQLite3Table::field_value(int field) {
  check_results();

  if (field < 0 || field > cols_ - 1) {
    throw CppSQLite3Exception(cppsqlite_error, "Invalid field index requested",
                              dont_delete_msg);
  }

  const int index = (current_row_ * cols_) + cols_ + field;
  return results_[index];
}

const char* CppSQLite3Table::field_value(const char* field) {
  check_results();

  if (field != nullptr) {
    for (int field_number = 0; field_number < cols_; field_number++) {
      if (strcmp(field, results_[field_number]) == 0) {
        const int index = (current_row_ * cols_) + cols_ + field_number;
        return results_[index];
      }
    }
  }

  throw CppSQLite3Exception(cppsqlite_error, "Invalid field name requested",
                            dont_delete_msg);
}

int CppSQLite3Table::get_int_field(int field, int null_value /*=0*/) {
  if (field_is_null(field)) {
    return null_value;
  }
  return atoi(field_value(field));
}

int CppSQLite3Table::get_int_field(const char* field, int null_value /*=0*/) {
  if (field_is_null(field)) {
    return null_value;
  }
  return atoi(field_value(field));
}

double CppSQLite3Table::get_float_field(int field,
                                        double f_null_value /*=0.0*/) {
  if (field_is_null(field)) {
    return f_null_value;
  }
  return atof(field_value(field));
}

double CppSQLite3Table::get_float_field(const char* field,
                                        double f_null_value /*=0.0*/) {
  if (field_is_null(field)) {
    return f_null_value;
  }
  return atof(field_value(field));
}

const char* CppSQLite3Table::get_string_field(int field,
                                              const char* null_value /*=""*/) {
  if (field_is_null(field)) {
    return null_value;
  }
  return field_value(field);
}

const char* CppSQLite3Table::get_string_field(const char* field,
                                              const char* null_value /*=""*/) {
  if (field_is_null(field)) {
    return null_value;
  }
  return field_value(field);
}

bool CppSQLite3Table::field_is_null(int field) {
  check_results();
  return (field_value(field) == nullptr);
}

bool CppSQLite3Table::field_is_null(const char* field) {
  check_results();
  return (field_value(field) == nullptr);
}

const char* CppSQLite3Table::field_name(int col) {
  check_results();

  if (col < 0 || col > cols_ - 1) {
    throw CppSQLite3Exception(cppsqlite_error, "Invalid field index requested",
                              dont_delete_msg);
  }

  return results_[col];
}

void CppSQLite3Table::set_row(int row) {
  check_results();

  if (row < 0 || row > rows_ - 1) {
    throw CppSQLite3Exception(cppsqlite_error, "Invalid row index requested",
                              dont_delete_msg);
  }

  current_row_ = row;
}

void CppSQLite3Table::check_results() {
  if (results_ == nullptr) {
    throw CppSQLite3Exception(cppsqlite_error, "Null Results pointer",
                              dont_delete_msg);
  }
}

////////////////////////////////////////////////////////////////////////////////

CppSQLite3Statement::CppSQLite3Statement() : db_(nullptr), vm_(nullptr) {}

CppSQLite3Statement::CppSQLite3Statement(const CppSQLite3Statement& statement)
    : db_(statement.db_), vm_(statement.vm_) {
  // Only one object can own VM
  const_cast<CppSQLite3Statement&>(statement).vm_ = nullptr;
}

CppSQLite3Statement::CppSQLite3Statement(sqlite3* db, sqlite3_stmt* vm)
    : db_(db), vm_(vm) {}

CppSQLite3Statement::~CppSQLite3Statement() {
  try {
    finalize();
    // A destructor must not throw.
    // NOLINTNEXTLINE(bugprone-empty-catch)
  } catch (...) {
  }
}

CppSQLite3Statement& CppSQLite3Statement::operator=(
    const CppSQLite3Statement& statement) {
  // NewGUI port: self-assignment gave the statement up (mpVM = 0)
  if (this == &statement) {
    return *this;
  }
  db_ = statement.db_;
  vm_ = statement.vm_;
  // Only one object can own VM
  const_cast<CppSQLite3Statement&>(statement).vm_ = nullptr;
  return *this;
}

int CppSQLite3Statement::exec_dml() {
  check_db();
  check_vm();

  const char* error = nullptr;

  int ret = sqlite3_step(vm_);

  if (ret == SQLITE_DONE) {
    const int rows_changed = sqlite3_changes(db_);

    ret = sqlite3_reset(vm_);

    if (ret != SQLITE_OK) {
      error = sqlite3_errmsg(db_);
      throw CppSQLite3Exception(ret, (char*)error, dont_delete_msg);
    }

    return rows_changed;
  }
  ret = sqlite3_reset(vm_);
  error = sqlite3_errmsg(db_);
  throw CppSQLite3Exception(ret, (char*)error, dont_delete_msg);
}

CppSQLite3Query CppSQLite3Statement::exec_query() {
  check_db();
  check_vm();

  int ret = sqlite3_step(vm_);

  if (ret == SQLITE_DONE) {
    // no rows
    return {db_, vm_, true /*eof*/, false};
  }
  if (ret == SQLITE_ROW) {
    // at least 1 row
    return {db_, vm_, false /*eof*/, false};
  }
  ret = sqlite3_reset(vm_);
  const char* error = sqlite3_errmsg(db_);
  throw CppSQLite3Exception(ret, (char*)error, dont_delete_msg);
}

void CppSQLite3Statement::bind(int param, const char* value) {
  check_vm();
  const int res = sqlite3_bind_text(vm_, param, value, -1, SQLITE_TRANSIENT);

  if (res != SQLITE_OK) {
    throw CppSQLite3Exception(res, "Error binding string param",
                              dont_delete_msg);
  }
}

void CppSQLite3Statement::bind(int param, const int value) {
  check_vm();
  const int res = sqlite3_bind_int(vm_, param, value);

  if (res != SQLITE_OK) {
    throw CppSQLite3Exception(res, "Error binding int param", dont_delete_msg);
  }
}

void CppSQLite3Statement::bind(int param, const double value) {
  check_vm();
  const int res = sqlite3_bind_double(vm_, param, value);

  if (res != SQLITE_OK) {
    throw CppSQLite3Exception(res, "Error binding double param",
                              dont_delete_msg);
  }
}

void CppSQLite3Statement::bind(int param, const unsigned char* blob_value,
                               int len) {
  check_vm();
  const int res = sqlite3_bind_blob(vm_, param, (const void*)blob_value, len,
                                    SQLITE_TRANSIENT);

  if (res != SQLITE_OK) {
    throw CppSQLite3Exception(res, "Error binding blob param", dont_delete_msg);
  }
}

void CppSQLite3Statement::bind_null(int param) {
  check_vm();
  const int res = sqlite3_bind_null(vm_, param);

  if (res != SQLITE_OK) {
    throw CppSQLite3Exception(res, "Error binding NULL param", dont_delete_msg);
  }
}

int CppSQLite3Statement::bind_parameter_index(const char* param) {
  check_vm();

  const int param_index = sqlite3_bind_parameter_index(vm_, param);

  if (param_index == 0) {
    char buf[128];
    sprintf(buf, "Parameter '%s' is not valid for this statement", param);
    throw CppSQLite3Exception(cppsqlite_error, buf, dont_delete_msg);
  }

  return param_index;
}

void CppSQLite3Statement::bind(const char* param, const char* value) {
  const int param_index = bind_parameter_index(param);
  bind(param_index, value);
}

void CppSQLite3Statement::bind(const char* param, const int value) {
  const int param_index = bind_parameter_index(param);
  bind(param_index, value);
}

void CppSQLite3Statement::bind(const char* param, const double value) {
  const int param_index = bind_parameter_index(param);
  bind(param_index, value);
}

void CppSQLite3Statement::bind(const char* param,
                               const unsigned char* blob_value, int len) {
  const int param_index = bind_parameter_index(param);
  bind(param_index, blob_value, len);
}

void CppSQLite3Statement::bind_null(const char* param) {
  const int param_index = bind_parameter_index(param);
  bind_null(param_index);
}

void CppSQLite3Statement::reset() {
  if (vm_ != nullptr) {
    const int ret = sqlite3_reset(vm_);

    if (ret != SQLITE_OK) {
      const char* error = sqlite3_errmsg(db_);
      throw CppSQLite3Exception(ret, (char*)error, dont_delete_msg);
    }
  }
}

void CppSQLite3Statement::finalize() {
  if (vm_ != nullptr) {
    const int ret = sqlite3_finalize(vm_);
    vm_ = nullptr;

    if (ret != SQLITE_OK) {
      const char* error = sqlite3_errmsg(db_);
      throw CppSQLite3Exception(ret, (char*)error, dont_delete_msg);
    }
  }
}

void CppSQLite3Statement::check_db() {
  if (db_ == nullptr) {
    throw CppSQLite3Exception(cppsqlite_error, "Database not open",
                              dont_delete_msg);
  }
}

void CppSQLite3Statement::check_vm() {
  if (vm_ == nullptr) {
    throw CppSQLite3Exception(cppsqlite_error, "Null Virtual Machine pointer",
                              dont_delete_msg);
  }
}

////////////////////////////////////////////////////////////////////////////////

CppSQLite3DB::CppSQLite3DB() {
  // 60 seconds
}

CppSQLite3DB::CppSQLite3DB(const CppSQLite3DB& db) : db_(db.db_) {
  // 60 seconds
}

CppSQLite3DB::~CppSQLite3DB() {
  try {
    close();
    // A destructor must not throw.
    // NOLINTNEXTLINE(bugprone-empty-catch)
  } catch (...) {
  }
}

CppSQLite3DB& CppSQLite3DB::operator=(const CppSQLite3DB& db) {
  if (this == &db) {
    return *this;
  }
  db_ = db.db_;
  busy_timeout_ms_ = 60000;  // 60 seconds
  return *this;
}

void CppSQLite3DB::open(const char* file) {
  const int ret = sqlite3_open(file, &db_);

  if (ret != SQLITE_OK) {
    const char* error = sqlite3_errmsg(db_);
    throw CppSQLite3Exception(ret, (char*)error, dont_delete_msg);
  }

  set_busy_timeout(busy_timeout_ms_);
}

void CppSQLite3DB::close() {
  if (db_ != nullptr) {
    if (sqlite3_close(db_) == SQLITE_OK) {
      db_ = nullptr;
    } else {
      throw CppSQLite3Exception(cppsqlite_error, "Unable to close database",
                                dont_delete_msg);
    }
  }
}

CppSQLite3Statement CppSQLite3DB::compile_statement(const char* sql) {
  check_db();

  sqlite3_stmt* vm = compile(sql);
  return {db_, vm};
}

bool CppSQLite3DB::table_exists(const char* table) {
  char sql[256];
  sprintf(sql,
          "select count(*) from sqlite_master where type='table' and name='%s'",
          table);
  const int ret = exec_scalar(sql);
  return (ret > 0);
}

int CppSQLite3DB::exec_dml(const char* sql) {
  check_db();

  char* error = nullptr;

  const int ret = sqlite3_exec(db_, sql, nullptr, nullptr, &error);

  if (ret == SQLITE_OK) {
    return sqlite3_changes(db_);
  }
  throw CppSQLite3Exception(ret, error);
}

CppSQLite3Query CppSQLite3DB::exec_query(const char* sql) {
  check_db();

  sqlite3_stmt* vm = compile(sql);

  int ret = sqlite3_step(vm);

  if (ret == SQLITE_DONE) {
    // no rows
    return {db_, vm, true /*eof*/};
  }
  if (ret == SQLITE_ROW) {
    // at least 1 row
    return {db_, vm, false /*eof*/};
  }
  ret = sqlite3_finalize(vm);
  const char* error = sqlite3_errmsg(db_);
  throw CppSQLite3Exception(ret, (char*)error, dont_delete_msg);
}

int CppSQLite3DB::exec_scalar(const char* sql, int null_value /*=0*/) {
  CppSQLite3Query q = exec_query(sql);

  if (q.eof() || q.num_fields() < 1) {
    throw CppSQLite3Exception(cppsqlite_error, "Invalid scalar query",
                              dont_delete_msg);
  }

  return q.get_int_field(0, null_value);
}

CppSQLite3Table CppSQLite3DB::get_table(const char* sql) {
  check_db();

  char* error = nullptr;
  char** results = nullptr;
  int ret = 0;
  int rows(0);
  int cols(0);

  ret = sqlite3_get_table(db_, sql, &results, &rows, &cols, &error);

  if (ret == SQLITE_OK) {
    return {results, rows, cols};
  }
  throw CppSQLite3Exception(ret, error);
}

sqlite_int64 CppSQLite3DB::last_row_id() {
  return sqlite3_last_insert_rowid(db_);
}

void CppSQLite3DB::set_busy_timeout(int millisecs) {
  busy_timeout_ms_ = millisecs;
  sqlite3_busy_timeout(db_, busy_timeout_ms_);
}

void CppSQLite3DB::check_db() {
  if (db_ == nullptr) {
    throw CppSQLite3Exception(cppsqlite_error, "Database not open",
                              dont_delete_msg);
  }
}

sqlite3_stmt* CppSQLite3DB::compile(const char* sql) {
  check_db();

  const char* tail = nullptr;
  sqlite3_stmt* vm = nullptr;

  const int ret = sqlite3_prepare_v2(db_, sql, -1, &vm, &tail);

  if (ret != SQLITE_OK) {
    const char* error = sqlite3_errmsg(db_);
    throw CppSQLite3Exception(ret, (char*)error, dont_delete_msg);
  }

  return vm;
}

bool CppSQLite3DB::is_auto_commit_on() {
  check_db();
  return (sqlite3_get_autocommit(db_) != 0) ? true : false;
}

////////////////////////////////////////////////////////////////////////////////
// SQLite encode.c reproduced here, containing implementation notes and source
// for sqlite3_encode_binary() and sqlite3_decode_binary()
////////////////////////////////////////////////////////////////////////////////

/*
** 2002 April 25
**
** The author disclaims copyright to this source code.  In place of
** a legal notice, here is a blessing:
**
**    May you do good and not evil.
**    May you find forgiveness for yourself and forgive others.
**    May you share freely, never taking more than you give.
**
*************************************************************************
** This file contains helper routines used to translate binary data into
** a null-terminated string (suitable for use in SQLite) and back again.
** These are convenience routines for use by people who want to store binary
** data in an SQLite database.  The code in this file is not used by any other
** part of the SQLite library.
**
** $Id: encode.c,v 1.10 2004/01/14 21:59:23 drh Exp $
*/

/*
** How This Encoder Works
**
** The output is allowed to contain any character except 0x27 (') and
** 0x00.  This is accomplished by using an escape character to encode
** 0x27 and 0x00 as a two-byte sequence.  The escape character is always
** 0x01.  An 0x00 is encoded as the two byte sequence 0x01 0x01.  The
** 0x27 character is encoded as the two byte sequence 0x01 0x03.  Finally,
** the escape character itself is encoded as the two-character sequence
** 0x01 0x02.
**
** To summarize, the encoder works by using an escape sequences as follows:
**
**       0x00  ->  0x01 0x01
**       0x01  ->  0x01 0x02
**       0x27  ->  0x01 0x03
**
** If that were all the encoder did, it would work, but in certain cases
** it could double the size of the encoded string.  For example, to
** encode a string of 100 0x27 characters would require 100 instances of
** the 0x01 0x03 escape sequence resulting in a 200-character output.
** We would prefer to keep the size of the encoded string smaller than
** this.
**
** To minimize the encoding size, we first add a fixed offset value to each
** byte in the sequence.  The addition is modulo 256.  (That is to say, if
** the sum of the original character value and the offset exceeds 256, then
** the higher order bits are truncated.)  The offset is chosen to minimize
** the number of characters in the string that need to be escaped.  For
** example, in the case above where the string was composed of 100 0x27
** characters, the offset might be 0x01.  Each of the 0x27 characters would
** then be converted into an 0x28 character which would not need to be
** escaped at all and so the 100 character input string would be converted
** into just 100 characters of output.  Actually 101 characters of output -
** we have to record the offset used as the first byte in the sequence so
** that the string can be decoded.  Since the offset value is stored as
** part of the output string and the output string is not allowed to contain
** characters 0x00 or 0x27, the offset cannot be 0x00 or 0x27.
**
** Here, then, are the encoding steps:
**
**     (1)   Choose an offset value and make it the first character of
**           output.
**
**     (2)   Copy each input character into the output buffer, one by
**           one, adding the offset value as you copy.
**
**     (3)   If the value of an input character plus offset is 0x00, replace
**           that one character by the two-character sequence 0x01 0x01.
**           If the sum is 0x01, replace it with 0x01 0x02.  If the sum
**           is 0x27, replace it with 0x01 0x03.
**
**     (4)   Put a 0x00 terminator at the end of the output.
**
** Decoding is obvious:
**
**     (5)   Copy encoded characters except the first into the decode
**           buffer.  Set the first encoded character aside for use as
**           the offset in step 7 below.
**
**     (6)   Convert each 0x01 0x01 sequence into a single character 0x00.
**           Convert 0x01 0x02 into 0x01.  Convert 0x01 0x03 into 0x27.
**
**     (7)   Subtract the offset value that was the first character of
**           the encoded buffer from all characters in the output buffer.
**
** The only tricky part is step (1) - how to compute an offset value to
** minimize the size of the output buffer.  This is accomplished by testing
** all offset values and picking the one that results in the fewest number
** of escapes.  To do that, we first scan the entire input and count the
** number of occurrences of each character value in the input.  Suppose
** the number of 0x00 characters is N(0), the number of occurrences of 0x01
** is N(1), and so forth up to the number of occurrences of 0xff is N(255).
** An offset of 0 is not allowed so we don't have to test it.  The number
** of escapes required for an offset of 1 is N(1)+N(2)+N(40).  The number
** of escapes required for an offset of 2 is N(2)+N(3)+N(41).  And so forth.
** In this way we find the offset that gives the minimum number of escapes,
** and thus minimizes the length of the output string.
*/

/*
** Encode a binary buffer "in" of size n bytes so that it contains
** no instances of characters '\'' or '\000'.  The output is
** null-terminated and can be used as a string value in an INSERT
** or UPDATE statement.  Use sqlite3_decode_binary() to convert the
** string back into its original binary.
**
** The result is written into a preallocated output buffer "out".
** "out" must be able to hold at least 2 +(257*n)/254 bytes.
** In other words, the output will be expanded by as much as 3
** bytes for every 254 bytes of input plus 2 bytes of fixed overhead.
** (This is approximately 2 + 1.0118*n or about a 1.2% size increase.)
**
** The return value is the number of characters in the encoded
** string, excluding the "\000" terminator.
*/
int sqlite3_encode_binary(const unsigned char* in, int n, unsigned char* out) {
  int i = 0;
  int j = 0;
  int m = 0;
  // set for GCC (-Wmaybe-uninitialized): for n > 0 the loop below always sets
  // it
  int e = 0;
  int cnt[256];
  if (n <= 0) {
    out[0] = 'x';
    out[1] = 0;
    return 1;
  }
  memset(cnt, 0, sizeof(cnt));
  for (i = n - 1; i >= 0; i--) {
    cnt[in[i]]++;
  }
  m = n;
  for (i = 1; i < 256; i++) {
    int sum = 0;
    if (i == '\'') {
      continue;
    }
    sum = cnt[i] + cnt[(i + 1) & 0xff] + cnt[(i + '\'') & 0xff];
    if (sum < m) {
      m = sum;
      e = i;
      if (m == 0) {
        break;
      }
    }
  }
  out[0] = static_cast<unsigned char>(e);
  j = 1;
  for (i = 0; i < n; i++) {
    const int c = (in[i] - e) & 0xff;
    if (c == 0) {
      out[j++] = 1;
      out[j++] = 1;
    } else if (c == 1) {
      out[j++] = 1;
      out[j++] = 2;
    } else if (c == '\'') {
      out[j++] = 1;
      out[j++] = 3;
    } else {
      out[j++] = static_cast<unsigned char>(c);
    }
  }
  out[j] = 0;
  return j;
}

/*
** Decode the string "in" into binary data and write it into "out".
** This routine reverses the encoding created by sqlite3_encode_binary().
** The output will always be a few bytes less than the input.  The number
** of bytes of output is returned.  If the input is not a well-formed
** encoding, -1 is returned.
**
** The "in" and "out" parameters may point to the same buffer in order
** to decode a string in place.
*/
int sqlite3_decode_binary(const unsigned char* in, unsigned char* out) {
  int i = 0;
  int c = 0;
  int e = 0;
  e = *(in++);
  i = 0;
  while ((c = *(in++)) != 0) {
    if (c == 1) {
      c = *(in++);
      if (c == 1) {
        c = 0;
      } else if (c == 2) {
        c = 1;
      } else if (c == 3) {
        c = '\'';
      } else {
        return -1;
      }
    }
    out[i++] = static_cast<unsigned char>((c + e) & 0xff);
  }
  return i;
}

}  // namespace capitalbe_app
