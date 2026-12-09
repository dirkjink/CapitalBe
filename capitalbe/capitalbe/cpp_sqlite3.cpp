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
#include <format>
#include <string>
#include <utility>

namespace capitalbe_app {

namespace {

// The exception for an error message that SQLite allocated; frees it.
CppSQLite3Exception sqlite_exception(int err_code, char* err_mess) {
  CppSQLite3Exception exception(err_code, err_mess);
  sqlite3_free(err_mess);
  return exception;
}

}  // namespace

CppSQLite3Exception::CppSQLite3Exception(const int err_code,
                                         const char* err_mess)
    : err_code_(err_code),
      err_mess_(std::format("{}[{}]: {}", error_code_as_string(err_code),
                            err_code, (err_mess != nullptr) ? err_mess : "")) {}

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

////////////////////////////////////////////////////////////////////////////////

CppSQLite3Buffer::CppSQLite3Buffer() = default;

CppSQLite3Buffer::~CppSQLite3Buffer() { clear(); }

void CppSQLite3Buffer::clear() {
  if (buf_ != nullptr) {
    sqlite3_free(buf_);
    buf_ = nullptr;
  }
}

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////

CppSQLite3Query::CppSQLite3Query()
    : vm_(nullptr), eof_(true), cols_(0), own_vm_(false) {}

CppSQLite3Query::CppSQLite3Query(CppSQLite3Query&& query) noexcept
    : db_(query.db_),
      vm_(std::exchange(query.vm_, nullptr)),
      eof_(query.eof_),
      cols_(query.cols_),
      own_vm_(query.own_vm_) {}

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

CppSQLite3Query& CppSQLite3Query::operator=(CppSQLite3Query&& query) noexcept {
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
  db_ = query.db_;
  vm_ = std::exchange(query.vm_, nullptr);
  eof_ = query.eof_;
  cols_ = query.cols_;
  own_vm_ = query.own_vm_;
  return *this;
}

int CppSQLite3Query::num_fields() {
  check_vm();
  return cols_;
}

int CppSQLite3Query::field_data_type(int col) {
  // NewGUI port: an empty query (see eof()) has only NULL fields
  if (vm_ == nullptr) {
    return SQLITE_NULL;
  }
  check_vm();

  if (col < 0 || col > cols_ - 1) {
    throw CppSQLite3Exception(cppsqlite_error, "Invalid field index requested");
  }

  return sqlite3_column_type(vm_, col);
}

int CppSQLite3Query::get_int_field(int field, int null_value /*=0*/) {
  if (field_data_type(field) == SQLITE_NULL) {
    return null_value;
  }
  return sqlite3_column_int(vm_, field);
}

sqlite_int64 CppSQLite3Query::get_int64_field(int field,
                                              sqlite_int64 null_value /*=0*/) {
  if (field_data_type(field) == SQLITE_NULL) {
    return null_value;
  }
  return sqlite3_column_int64(vm_, field);
}

const char* CppSQLite3Query::get_string_field(int field,
                                              const char* null_value /*=""*/) {
  if (field_data_type(field) == SQLITE_NULL) {
    return null_value;
  }
  // SQLite returns its UTF-8 text as unsigned char.
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return reinterpret_cast<const char*>(sqlite3_column_text(vm_, field));
}

bool CppSQLite3Query::field_is_null(int field) {
  return (field_data_type(field) == SQLITE_NULL);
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
    throw CppSQLite3Exception(ret, error);
  }
}

void CppSQLite3Query::finalize() {
  if ((vm_ != nullptr) && own_vm_) {
    const int ret = sqlite3_finalize(vm_);
    vm_ = nullptr;
    if (ret != SQLITE_OK) {
      const char* error = sqlite3_errmsg(db_);
      throw CppSQLite3Exception(ret, error);
    }
  }
}

void CppSQLite3Query::check_vm() {
  if (vm_ == nullptr) {
    throw CppSQLite3Exception(cppsqlite_error, "Null Virtual Machine pointer");
  }
}

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////

CppSQLite3DB::CppSQLite3DB() {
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

void CppSQLite3DB::open(const char* file) {
  const int ret = sqlite3_open(file, &db_);

  if (ret != SQLITE_OK) {
    const char* error = sqlite3_errmsg(db_);
    throw CppSQLite3Exception(ret, error);
  }

  set_busy_timeout(busy_timeout_ms_);
}

void CppSQLite3DB::close() {
  if (db_ != nullptr) {
    if (sqlite3_close(db_) == SQLITE_OK) {
      db_ = nullptr;
    } else {
      throw CppSQLite3Exception(cppsqlite_error, "Unable to close database");
    }
  }
}

bool CppSQLite3DB::table_exists(const char* table) {
  CppSQLite3Buffer sql;
  sql.format(
      "select count(*) from sqlite_master where type='table' and name='%q'",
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
  throw sqlite_exception(ret, error);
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
  throw CppSQLite3Exception(ret, error);
}

int CppSQLite3DB::exec_scalar(const char* sql, int null_value /*=0*/) {
  CppSQLite3Query q = exec_query(sql);

  if (q.eof() || q.num_fields() < 1) {
    throw CppSQLite3Exception(cppsqlite_error, "Invalid scalar query");
  }

  return q.get_int_field(0, null_value);
}

void CppSQLite3DB::set_busy_timeout(int millisecs) {
  busy_timeout_ms_ = millisecs;
  sqlite3_busy_timeout(db_, busy_timeout_ms_);
}

void CppSQLite3DB::check_db() {
  if (db_ == nullptr) {
    throw CppSQLite3Exception(cppsqlite_error, "Database not open");
  }
}

sqlite3_stmt* CppSQLite3DB::compile(const char* sql) {
  check_db();

  const char* tail = nullptr;
  sqlite3_stmt* vm = nullptr;

  const int ret = sqlite3_prepare_v2(db_, sql, -1, &vm, &tail);

  if (ret != SQLITE_OK) {
    const char* error = sqlite3_errmsg(db_);
    throw CppSQLite3Exception(ret, error);
  }

  return vm;
}

}  // namespace capitalbe_app
