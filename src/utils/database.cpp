// written by bastiaan konings schuiling 2008 - 2014
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "database.hpp"

#include "base/log.hpp"

#include "libs/sqlite3/sqlite3.h"

namespace blunted {

  Database::Database() : db(0) {
  }

  Database::~Database() {
    if (db) sqlite3_close(db);
  }


  bool Database::Load(const std::string &filename) {

    // close previously opened db
    if (db) sqlite3_close(db);

    int value = sqlite3_open_v2(filename.c_str(), &db, SQLITE_OPEN_READWRITE, 0);
    if (value) {
      //Log(e_FatalError, "Database", "Database", "Could not open database '" + filename + "'");
      return false;
    }
    AddNicknameColumn();
    return true;
  }

  // apodos (menu/editor.cpp, narración): las bases y partidas guardadas de antes no tienen la columna; se agrega al abrirlas
  void Database::AddNicknameColumn() {
    // festejo y cara elegidos en el editor (0 = al azar / automático)
    const char *cols[6] = { "nickname", "celebration", "eyes", "eyecolor", "nose", "lips" };
    bool hasPlayers = false, has[6] = { false, false, false, false, false, false };
    sqlite3_stmt *st = 0;
    if (sqlite3_prepare_v2(db, "pragma table_info(players)", -1, &st, 0) == SQLITE_OK) {
      while (sqlite3_step(st) == SQLITE_ROW) {
        hasPlayers = true;
        const char *col = (const char*)sqlite3_column_text(st, 1);
        for (int i = 0; i < 6; i++) if (col && std::string(col) == cols[i]) has[i] = true;
      }
    }
    sqlite3_finalize(st);
    if (!hasPlayers) return;
    if (!has[0]) sqlite3_exec(db, "alter table players add column nickname VARCHAR(64) default ''", 0, 0, 0);
    for (int i = 1; i < 6; i++) if (!has[i]) sqlite3_exec(db, ("alter table players add column " + std::string(cols[i]) + " INTEGER default 0").c_str(), 0, 0, 0);
  }

  DatabaseResult *Database::Query(const std::string &query) {

    int rows, columns;
    char **result;
    char *errorMsg = 0;

    int returnValue = sqlite3_get_table(db, query.c_str(), &result, &rows, &columns, &errorMsg);
    if (errorMsg) {
      std::string errorMsgStr = errorMsg;
      Log(e_FatalError, "Database", "Query", "SQLite error message: '" + errorMsgStr + "'");
      sqlite3_free(errorMsg);
    }

    DatabaseResult *dbresult = new DatabaseResult();

    // header
    for (int i = 0; i < columns; i++) {
      //printf("1st row heading: %s\n", result[i]);
      dbresult->header.push_back(result[i]);
    }

    // data
    for (int r = 0; r < rows; r++) {
      std::vector<std::string> tmpRow;
      for (int c = 0; c < columns; c++) {
        if (result[(r + 1) * columns + c] == NULL) {
          tmpRow.push_back("");
        } else {
          //printf("data: %s\n", result[(r + 1) * columns + c]);
          tmpRow.push_back(result[(r + 1) * columns + c]);
        }
      }
      dbresult->data.push_back(tmpRow);
    }

    sqlite3_free_table(result);

    return dbresult;

  }

}
