# MiniRDBMS – SQL Query Engine with Persistent Storage

![MiniRDBMS – SQL Query Engine with Persistent Storage](assets/banner.png)

## Overview

MiniRDBMS is a **C++17** command-line database engine. It parses SQL, validates rows, and runs queries locally. Tables survive a restart because the engine saves each table’s schema and records as CSV files. You can follow a query from the terminal to the files on disk without installing a database server.

[Quick start](#quick-start) · [SQL support](#sql-support) · [How joins work](#how-joins-work) · [Storage](#storage) · [Source guide](#source-guide)

## Quick start

### 1. Build and launch

- Install a C++17-capable MinGW-w64 compiler on Windows.
- The launcher checks `C:\msys64\ucrt64\bin\g++.exe` first, then searches `PATH`.
- Open PowerShell in the folder containing [run.cmd](run.cmd) and run the following command.

```powershell
.\run.cmd
```

- The launcher compiles the engine in a temporary directory and opens the main menu.
- If `g++` is missing, add your compiler's `bin` directory to `PATH` and reopen PowerShell.

### 2. Create a database and query student scores

1. Choose **1** to create a database called `practice`.
2. Choose **2** and enter `practice` to select it.
3. At the `SQL>` prompt, enter one statement per line.

```sql
CREATE TABLE students (id INT PRIMARY KEY, name STRING, marks INT);
INSERT INTO students VALUES (1, 'Ravi', 72);
INSERT INTO students VALUES (2, 'Mira', 91);
INSERT INTO students VALUES (3, 'Lee', 55);
UPDATE students SET marks = 84 WHERE id = 1;
SELECT name, marks FROM students WHERE marks >= 60 ORDER BY marks DESC;
```

- **Filter** keeps students with at least 60 marks.
- **Sort** puts the highest score first.

| name | marks |
| ---- | ----: |
| Mira |    91 |
| Ravi |    84 |

### 3. Summarize scores and delete a record

1. Calculate statistics for the qualifying students.
2. Delete the student with ID `3`.
3. List the remaining students in ID order.

```sql
SELECT COUNT(*), SUM(marks), AVG(marks), MIN(marks), MAX(marks) FROM students WHERE marks >= 60;
DELETE FROM students WHERE id = 3;
SELECT * FROM students ORDER BY id;
```

- **Count** of qualifying students is 2.
- **Total** is 175 and **average** is 87.5.
- **Minimum** is 84 and **maximum** is 91.

### 4. Verify persistence

1. Type `EXIT` to return to the menu and choose **4** to quit.
2. Run `.\run.cmd` again and choose **2** to select `practice`.
3. Run `SELECT * FROM students ORDER BY id;`.
4. Confirm that Ravi still has 84 marks and Mira has 91.

- [students.sql](examples/students.sql) contains the SQL statements from steps 2 and 3.
- Use a fresh database for each repeat to avoid duplicate tables and keys.

## SQL support

- **Define tables** — Create, show, rename, truncate, and drop tables
- **Declare columns** — `INT`, `FLOAT`, `BOOL` or `BOOLEAN`, `STRING`, `DATE`
- **Enforce keys** — An optional single-column primary key rejects duplicate and `NULL` values
- **Change records** — `INSERT`, `UPDATE`, `DELETE`
- **Query records** — Select specific columns or `*`, filter with `WHERE`, sort with `ORDER BY`
- **Aggregate** — `COUNT`, `SUM`, `AVG`, `MIN`, `MAX`
- **Join tables** — `INNER`, `LEFT`, `RIGHT`, and `FULL` equality joins

### Limits

- Keep datasets small because queries load rows into memory.
- Use one condition per `WHERE` clause and one sort column per `ORDER BY` clause.
- Run aggregates on a single table.

## How joins work

1. If you are at the `SQL>` prompt, type `EXIT` to return to the menu. Choose **1** to create a fresh database, then **2** to select it.
2. Run [demo.sql](examples/demo.sql) one statement at a time.
3. Compare the final query and its output with the example below.

```sql
SELECT name, department_name FROM employees INNER JOIN departments ON department_id = id;
```

| name    | department_name |
| ------- | --------------- |
| Alice   | HR              |
| Bob     | Engineering     |
| Charlie | Engineering     |
| Diana   | Marketing       |

### Hash join algorithm

1. **Build** a hash map from each right-hand key to a list of row positions.
2. **Probe** the map with each left-hand key.
3. **Emit** every matching pair, preserving multiple matches for the same key.
4. **Track** unmatched rows for outer joins.

## Storage

- The launcher runs from the project root.
- Each database has a catalog and one directory per table.
- The student walkthrough creates the following files.

```text
Databases/
├── information_schema.csv  # Database catalog
├── baseDb/                 # Default database
│   └── tables.csv
└── practice/
    ├── tables.csv          # Table catalog
    └── students/
        ├── columns.csv     # Column names, types, and primary key definition
        └── data.csv        # Saved rows
```

- Git ignores `Databases/`, so local records stay out of the repository.
- Run the SQL examples to recreate sample data after cloning.

## Source guide

```mermaid
flowchart LR
    A[Terminal] --> B[SQL parser]
    B --> C[Table operations]
    B --> D[Hash join]
    C <--> E[CSV files]
    D --> F[Results]
    C --> F
```

- **[main.cpp](src/main.cpp)** — Database menu and SQL prompt
- **[sqlparser.cpp](src/sqlparser.cpp)** — Tokenization, parsing, and query execution
- **[database.cpp](src/database.cpp)** — Database selection and catalog management
- **[table.cpp](src/table.cpp)** — Schema validation, primary keys, and row storage
- **[join.cpp](src/join.cpp)** — Hash lookups and outer join handling
- **[globals.cpp](src/globals.cpp)** — Shared data types and formatting helpers

## Contributing

- **Bug reports** should include the SQL statements, expected result, and actual output.
- **Pull requests** should include a small query that demonstrates the change. Run both examples in fresh databases before submitting.

Made with ❤️ by Jasneet Arora
