# SQLite

SQLite 3.54.1 amalgamation (`sqlite3.c`, `sqlite3.h`). SQLite is in the public domain.

Source: the copy bundled with the better-sqlite3 13.2.0 npm package, built from the SQLite 3.54.1
source tree. It carries one small change from that package, in `sqlite3.c`: the month and year
entries of the date unit table use constants instead of `30.0*86400.0` and `365.0*86400.0`.
To use the file straight from sqlite.org, replace both files with the ones from the
`sqlite-amalgamation` download; nothing else in the project depends on the difference.

How the project builds it:

    SQLITE_DQS=0                      double-quoted text is an identifier only, never a string
    SQLITE_OMIT_LOAD_EXTENSION        the program never loads extensions, so the feature is removed
    SQLITE_DEFAULT_FOREIGN_KEYS=1     foreign keys are on for every connection

CMake builds it as the `sqlite3_vendored` library. The Visual Studio project compiles
`sqlite3.c` as C with the same definitions.
