/* ============================================================================
 * Program Name: EECS 348 Assignment 8 - MySQL Facade and CSV Database Application
 * Source / Authorship: Adapted from the Assignment 7 implementation. 
 *          Adapted by: Isaac King
 *             AI used: ChatGPT
 * Description: Uses a MySQL Facade with one public SQL execution method,
 *              creates the five assignment tables, loads their records from
 *              CSV files, and executes the 12 Assignment 7 queries.
 * Inputs: MySQL connection settings, plus course.csv, enrollment.csv,
 *         faculty.csv, offering.csv, and student.csv in the working directory.
 * Output: SELECT results printed as aligned ASCII tables.
 * Organization: The program is divided into a database Facade, a query
 *               specification structure, an application class, and main().
 *
 * Important: Supply the database password as the first command-line argument.
 * Example: ./Assignment8 YOUR_MYSQL_PASSWORD - PJ5ki5N3mqAz
 * ============================================================================
 */

// Standard input/output, formatting, strings, and container utilities.
#include <iostream>
#include <iomanip>
#include <string>
#include <vector>
#include <memory>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <cctype>
#include <stdexcept>

// MySQL Connector/C++ headers used to connect to the server and execute SQL.
#include <mysql_driver.h>
#include <mysql_connection.h>
#include <cppconn/statement.h>
#include <cppconn/resultset.h>
#include <cppconn/resultset_metadata.h>
#include <cppconn/exception.h>

// ============================================================================
// MySQL Facade
// Public database interface: sqlCommand(const std::string&).
// Connection setup, command execution, and SELECT display are hidden inside.
// ============================================================================
// Block Attribution: Class DatabaseConnection (MySQL Facade)
// Source / Authorship: Adapted for the Assignment 8 Facade requirement.
// Description: Hides the details of connecting to MySQL, executing SQL commands,
//              and displaying SELECT results behind one public method.
class DatabaseConnection {
    // Connection settings supplied by main().
private:
    std::string host;
    std::string username;
    std::string password;
    std::string schemaName;

    // Driver creates the connection; smart pointers manage connection resources.
    sql::mysql::MySQL_Driver* driver;
    std::unique_ptr<sql::Connection> conn;
    std::unique_ptr<sql::Statement> stmt;

    // Establish the connection only when the first SQL command is submitted.
    void ensureConnected() {
        // A null connection means that the application has not connected yet.
        if (!conn) {
            // Retrieve the MySQL driver provided by Connector/C++.
            driver = sql::mysql::get_mysql_driver_instance();
            // Connect using the configured host, username, and password.
            conn.reset(driver->connect(host, username, password));
            // Select the database schema used by this assignment.
            conn->setSchema(schemaName);
            // Create one reusable statement object for later commands.
            stmt.reset(conn->createStatement());
        }
    }

    // Print a horizontal divider using the calculated width of each column.
    void printDivider(const std::vector<size_t>& widths) const {
        std::cout << "+";
        // Draw one segment for every result column.
        for (size_t width : widths) {
            std::cout << std::string(width + 2, '-') << "+";
        }
        std::cout << "\n";
    }

    // Read a SELECT result set and display it as an aligned ASCII table.
    void printResult(sql::ResultSet* result) const {
        // Retrieve metadata so the output can use the query's column labels.
        sql::ResultSetMetaData* metadata = result->getMetaData();
        const int columnCount = static_cast<int>(metadata->getColumnCount());

        // Store column headings, widths, and all rows before printing.
        std::vector<std::string> headers(columnCount);
        std::vector<size_t> widths(columnCount, 0);
        std::vector<std::vector<std::string> > rows;

        // Initialize each column width to at least its heading length.
        for (int column = 0; column < columnCount; ++column) {
            headers[column] = metadata->getColumnLabel(column + 1);
            widths[column] = headers[column].size();
        }

        // Read each result row and determine whether any cell needs more space.
        while (result->next()) {
            std::vector<std::string> row(columnCount);
            for (int column = 0; column < columnCount; ++column) {
                // Display SQL NULL explicitly; otherwise retrieve the cell value.
                row[column] = result->isNull(column + 1)
                    ? "NULL"
                    : result->getString(column + 1);
                widths[column] = std::max(widths[column], row[column].size());
            }
            // Save the completed row for the table-printing pass.
            rows.push_back(row);
        }

        // Print the heading row between horizontal dividers.
        printDivider(widths);
        std::cout << "|";
        for (int column = 0; column < columnCount; ++column) {
            std::cout << " " << std::left
                      << std::setw(static_cast<int>(widths[column]))
                      << headers[column] << " |";
        }
        std::cout << "\n";
        printDivider(widths);

        // Print every stored data row using the width calculated above.
        for (size_t row = 0; row < rows.size(); ++row) {
            std::cout << "|";
            for (int column = 0; column < columnCount; ++column) {
                std::cout << " " << std::left
                          << std::setw(static_cast<int>(widths[column]))
                          << rows[row][column] << " |";
            }
            std::cout << "\n";
        }

        // Close the table and report how many rows the query returned.
        printDivider(widths);
        std::cout << rows.size() << " row(s) returned.\n\n";
    }

public:
    // Save the connection settings; the actual connection is opened on demand.
    DatabaseConnection(const std::string& dbHost,
                       const std::string& dbUser,
                       const std::string& dbPass,
                       const std::string& dbSchema)
        : host(dbHost), username(dbUser), password(dbPass),
          schemaName(dbSchema), driver(nullptr), conn(nullptr), stmt(nullptr) {}

    // The one public database operation required by the assignment.
    // The Facade's only public database method: accepts any SQL command.
    void sqlCommand(std::string sqlQuery) {
        // Make sure a connection and statement are available first.
        ensureConnected();

        // Connector/C++ reports whether the command produced a result set.
        const bool hasResultSet = stmt->execute(sqlQuery);
        // SELECT statements produce a result set that can be displayed.
        if (hasResultSet) {
            // Own the returned result set with a smart pointer.
            std::unique_ptr<sql::ResultSet> result(stmt->getResultSet());
            if (result) {
                // Reuse the table formatter for the SELECT output.
                printResult(result.get());
            }
        }
    }
};

// ============================================================================
// Query description used by the Assignment 7 query set.
// ============================================================================
// Block Attribution: Struct QuerySpec
// Source / Authorship: Retains the structured query organization from Assignment 7.
// Description: Stores the number, prompt, optional data-changing SQL, and SELECT
//              statement for one of the 12 Assignment 7 queries.
struct QuerySpec {
    // Query number displayed before the query runs.
    int number;
    // Text describing the requested query result.
    std::string description;
    // Optional INSERT or UPDATE statement that runs before the SELECT.
    std::string preUpdateSql;
    // SELECT statement whose result is displayed.
    std::string selectSql;
};

// Block Attribution: Class UniversityDatabaseApp
// Source / Authorship: Adapted for Assignment 8 CSV loading and Facade execution.
// Description: Coordinates table creation, CSV imports, and execution of the
//              Assignment 7 query set through the MySQL Facade.
class UniversityDatabaseApp {
private:
    // Reference to the Facade; the application does not manage MySQL directly.
    DatabaseConnection& db;

    // Remove whitespace around a CSV field without changing its contents.
    static std::string trim(const std::string& value) {
        size_t first = 0;
        // Find the first character that is not whitespace.
        while (first < value.size() &&
               std::isspace(static_cast<unsigned char>(value[first]))) {
            ++first;
        }

        // Find the position just after the last non-whitespace character.
        size_t last = value.size();
        while (last > first &&
               std::isspace(static_cast<unsigned char>(value[last - 1]))) {
            --last;
        }
        // Return only the trimmed portion of the original field.
        return value.substr(first, last - first);
    }

    // Handles ordinary CSV quoting, including commas and escaped double quotes.
    // Split one CSV record into fields while respecting quoted commas.
    static std::vector<std::string> parseCsvLine(const std::string& line) {
        // 'fields' stores completed cells; 'field' stores the current cell.
        std::vector<std::string> fields;
        std::string field;
        // Track whether a comma is inside a quoted field.
        bool insideQuotes = false;

        // Examine each character so quoted commas are not treated as separators.
        for (size_t i = 0; i < line.size(); ++i) {
            const char ch = line[i];

            // A quote either begins/ends a quoted field or escapes another quote.
            if (ch == '"') {
                // Two consecutive quotes inside a quoted field represent one quote.
                if (insideQuotes && i + 1 < line.size() && line[i + 1] == '"') {
                    field += '"';
                    ++i;
                    // Otherwise, toggle whether the parser is inside quoted text.
                } else {
                    insideQuotes = !insideQuotes;
                }
            // A comma outside quotes marks the end of the current CSV field.
            } else if (ch == ',' && !insideQuotes) {
                fields.push_back(trim(field));
                field.clear();
                // Keep ordinary characters as part of the current field.
            } else {
                field += ch;
            }
        }

        // Add the final field because the line does not end with a comma.
        fields.push_back(trim(field));
        return fields;
    }

    // Wrap a text value in SQL quotes and escape special quote characters.
    static std::string sqlQuote(const std::string& value) {
        std::string escaped;
        // Build an escaped copy so apostrophes and backslashes remain valid.
        for (size_t i = 0; i < value.size(); ++i) {
            // Add an escape character before a quote or backslash.
            if (value[i] == '\\' || value[i] == '\'') {
                escaped += value[i];
            }
            escaped += value[i];
        }
        // Return the value as a SQL string literal.
        return "'" + escaped + "'";
    }

    // Convert a faculty date from M/D/YYYY into MySQL's YYYY-MM-DD format.
    static std::string convertDate(const std::string& date) {
        // CSV faculty dates are supplied as M/D/YYYY; MySQL DATE uses YYYY-MM-DD.
        // Read month, day, and year as separate parts divided by '/'.
        std::stringstream stream(date);
        std::string month, day, year;
        // Reject a date that does not contain all three expected parts.
        if (!std::getline(stream, month, '/') ||
            !std::getline(stream, day, '/') ||
            !std::getline(stream, year, '/')) {
            throw std::runtime_error("Invalid faculty date: " + date);
        }

        // Add leading zeroes so month and day always have two digits.
        if (month.size() == 1) month = "0" + month;
        if (day.size() == 1) day = "0" + day;
        // Assemble the date in the format expected by a MySQL DATE column.
        return year + "-" + month + "-" + day;
    }

    // Identify fields that should be inserted as numbers rather than quoted text.
    static bool isNumericColumn(const std::string& tableName, size_t index) {
        // CSV field indexes are zero-based and follow each file's column order.
        if (tableName == "Course") return index == 2;             // CrsUnits
        if (tableName == "Enrollment") return index == 0 || index == 2;
        if (tableName == "Faculty") return index == 7;           // FacSalary
        if (tableName == "Offering") return index == 0 || index == 3;
        if (tableName == "Student") return index == 7;           // StdGPA
        return false;
    }

    // Convert one CSV field into the appropriate SQL literal for its table.
    static std::string makeSqlValue(const std::string& tableName,
                                    size_t index,
                                    const std::string& rawValue) {
        // Remove extra whitespace before deciding how the value should be stored.
        const std::string value = trim(rawValue);

        // Empty CSV cells represent missing/NULL values in these source files.
        // Preserve missing CSV values as SQL NULL instead of an empty string.
        if (value.empty()) return "NULL";

        // Faculty hire dates require conversion before insertion.
        if (tableName == "Faculty" && index == 9) {
            return sqlQuote(convertDate(value));
        }

        // Numeric values must not be surrounded by SQL quotation marks.
        if (isNumericColumn(tableName, index)) {
            return value;
        }

        // All remaining nonempty values are inserted as quoted text.
        return sqlQuote(value);
    }

    // Read a CSV file and insert its records into the named table.
    // The column list explicitly maps CSV order to the destination table.
    // Read a CSV file and insert each data row into its matching MySQL table.
    void loadCsv(const std::string& filename,
                 const std::string& tableName,
                 const std::string& columnList,
                 size_t expectedColumnCount) {
        // Open the file relative to the program's current working directory.
        std::ifstream file(filename.c_str());
        // Stop with a useful message if the file cannot be opened.
        if (!file.is_open()) {
            throw std::runtime_error("Could not open CSV file: " + filename);
        }

        // The first line contains column headings, not a database record.
        std::string line;
        if (!std::getline(file, line)) {
            throw std::runtime_error("CSV file is empty: " + filename);
        }
        // Remove a possible UTF-8 byte-order mark from the first header cell.
        // Remove a possible UTF-8 byte-order mark from the first header cell.
        if (line.size() >= 3 &&
            static_cast<unsigned char>(line[0]) == 0xEF &&
            static_cast<unsigned char>(line[1]) == 0xBB &&
            static_cast<unsigned char>(line[2]) == 0xBF) {
            line.erase(0, 3);
        }

        // Start counting at one because the header occupies the first CSV line.
        size_t rowNumber = 1; // Header is row 1.
        // Process each remaining line as one CSV record.
        while (std::getline(file, line)) {
            ++rowNumber;
            // Remove the carriage return used by some Windows-formatted files.
            if (!line.empty() && line[line.size() - 1] == '\r') {
                line.erase(line.size() - 1);
            }
            // Ignore blank lines rather than trying to insert empty records.
            if (trim(line).empty()) continue;

            // Split the row into individual fields, honoring CSV quotation marks.
            const std::vector<std::string> fields = parseCsvLine(line);
            // Verify that the row has the expected number of columns.
            if (fields.size() != expectedColumnCount) {
                // Include the filename and row number to make bad data easier to find.
                std::ostringstream message;
                message << "Unexpected number of columns in " << filename
                        << " at CSV row " << rowNumber << ": expected "
                        << expectedColumnCount << ", found " << fields.size();
                throw std::runtime_error(message.str());
            }

            // Build a comma-separated list of SQL values for this row.
            std::string values;
            // Convert each field according to its destination column type.
            for (size_t i = 0; i < fields.size(); ++i) {
                if (i > 0) values += ", ";
                values += makeSqlValue(tableName, i, fields[i]);
            }

            // Build an INSERT statement using the explicit destination column list.
            const std::string insertSql =
                "INSERT INTO " + tableName + " (" + columnList + ") VALUES (" +
                values + ");";
            // Send the INSERT through the Facade rather than accessing MySQL directly.
            db.sqlCommand(insertSql);
        }

        // Detect file-reading errors that occurred after the file was opened.
        if (file.bad()) {
            throw std::runtime_error("Error while reading CSV file: " + filename);
        }

        // Report successful completion of this CSV import.
        std::cout << "Loaded " << filename << " into " << tableName << ".\n";
    }

    // Recreate the five tables using the schemas specified in Assignment 8.
    void createTables() {
        // Drop tables first so a previous run does not leave old assignment data.
        // Drop child/related tables first so rerunning the program is safe.
        db.sqlCommand("DROP TABLE IF EXISTS Enrollment;");
        db.sqlCommand("DROP TABLE IF EXISTS Offering;");
        db.sqlCommand("DROP TABLE IF EXISTS Student;");
        db.sqlCommand("DROP TABLE IF EXISTS Faculty;");
        db.sqlCommand("DROP TABLE IF EXISTS Course;");

        // Create Course with CourseNo as its primary key.
        db.sqlCommand(
            "CREATE TABLE Course ("
            "CourseNo CHAR(6), CrsDesc VARCHAR(50), CrsUnits INTEGER, "
            "PRIMARY KEY (CourseNo));");

        // Create Enrollment with a composite primary key.
        db.sqlCommand(
            "CREATE TABLE Enrollment ("
            "OfferNo INTEGER, StdNo CHAR(11), EnrGrade DECIMAL(3,2), "
            "PRIMARY KEY (OfferNo, StdNo));");

        // Create Faculty with the specified personal, department, and salary fields.
        db.sqlCommand(
            "CREATE TABLE Faculty ("
            "FacNo CHAR(11), FacFirstName VARCHAR(30), FacLastName VARCHAR(30), "
            "FacCity VARCHAR(30), FacState CHAR(2), FacDept CHAR(10), "
            "FacRank CHAR(4), FacSalary DECIMAL(10,2), FacSupervisor CHAR(11), "
            "FacHireDate DATE, FacZipCode CHAR(10), PRIMARY KEY (FacNo));");

        // Create Offering with the default meeting days of 'MW'.
        db.sqlCommand(
            "CREATE TABLE Offering ("
            "OfferNo INTEGER, CourseNo CHAR(6), OffTerm CHAR(6), OffYear INTEGER, "
            "OffLocation VARCHAR(30), OffTime VARCHAR(10), FacNo CHAR(11), "
            "OffDays CHAR(6) DEFAULT 'MW', PRIMARY KEY (OfferNo));");

        // Create Student with StdNo as its primary key and GPA defaulting to zero.
        db.sqlCommand(
            "CREATE TABLE Student ("
            "StdNo CHAR(11), StdFirstName VARCHAR(50), StdLastName VARCHAR(50), "
            "StdCity VARCHAR(50), StdState CHAR(2), StdZip CHAR(10), "
            "StdMajor CHAR(6), StdClass CHAR(6), StdGPA DECIMAL(3,2) DEFAULT 0, "
            "PRIMARY KEY (StdNo));");
    }

    // Import each CSV file using a column list that matches that file's layout.
    void populateTablesFromCsv() {
        // CSV columns are listed explicitly. Student's CSV has StdMajor,
        // StdClass, StdGPA before StdZip, unlike the table definition.
        // Import course descriptions and unit counts.
        loadCsv("course.csv", "Course",
                "CourseNo, CrsDesc, CrsUnits", 3);

        // Import faculty details, including supervisor and hire date.
        loadCsv("faculty.csv", "Faculty",
                "FacNo, FacFirstName, FacLastName, FacCity, FacState, FacDept, "
                "FacRank, FacSalary, FacSupervisor, FacHireDate, FacZipCode", 11);

        // Student CSV places major, class, and GPA before the ZIP code.
        loadCsv("student.csv", "Student",
                "StdNo, StdFirstName, StdLastName, StdCity, StdState, StdMajor, "
                "StdClass, StdGPA, StdZip", 9);

        // Import course offering details.
        loadCsv("offering.csv", "Offering",
                "OfferNo, CourseNo, OffTerm, OffYear, OffLocation, OffTime, "
                "FacNo, OffDays", 8);

        // Import the student enrollment and grade records.
        loadCsv("enrollment.csv", "Enrollment",
                "OfferNo, StdNo, EnrGrade", 3);
    }

public:
    // Keep the application connected to the same Facade instance.
    explicit UniversityDatabaseApp(DatabaseConnection& connection) : db(connection) {}

    // Run table creation before loading any CSV records.
    void initializeTables() {
        // Remove old tables and create the five required schemas.
        createTables();
        // Populate the newly created tables from the CSV files.
        populateTablesFromCsv();
    }

    // Define and execute the 12 SQL queries from Assignment 7.
    void runAllQueries() {
        // Each entry stores its display text and the SQL needed for that query.
        const std::vector<QuerySpec> queries = {
            // Query 1: Return all students whose major is IS.
            {1, "Retrieve all student information for those whose major is 'IS' from the Student table.", "",
             "SELECT * FROM Student WHERE StdMajor = 'IS';"},
            // Query 2: Find students enrolled in more than two offerings.
            {2, "Retrieve the student numbers (StdNo) of students who have enrolled in more than two courses from the Enrollment table.", "",
             "SELECT StdNo FROM Enrollment GROUP BY StdNo HAVING COUNT(*) > 2;"},
            // Query 3: Find faculty hired on or before December 31, 2010.
            {3, "List the first and last names of all professors from the Faculty table who have been employed for more than 15 years as of 2025, including those hired in 2010 or earlier.", "",
             "SELECT FacFirstName, FacLastName FROM Faculty WHERE FacHireDate <= '2010-12-31';"},
            // Query 4: Return distinct courses offered in Summer 2020.
            {4, "Retrieve all course numbers from the Offering table that were offered in Summer 2020.", "",
             "SELECT DISTINCT CourseNo FROM Offering WHERE OffTerm = 'SUMMER' AND OffYear = 2020;"},
            // Query 5: Find faculty whose ZIP code begins with 98114.
            {5, "List the first and last names of all professors from the Faculty table who live in Zip code 98114.", "",
             "SELECT FacFirstName, FacLastName FROM Faculty WHERE FacZipCode LIKE '98114%';"},
            // Query 6: Return the second-highest GPA, excluding the maximum GPA.
            {6, "Retrieve the second-highest GPA from the Student table.", "",
             "SELECT MAX(StdGPA) AS SecondHighestGPA FROM Student WHERE StdGPA < (SELECT MAX(StdGPA) FROM Student);"},
            // Query 7: Find people whose student and faculty numbers match.
            {7, "Retrieve the first and last names of individuals who appear in both the Student and Faculty tables.", "",
             "SELECT S.StdFirstName, S.StdLastName FROM Student S INNER JOIN Faculty F ON S.StdNo = F.FacNo;"},
            // Query 8: Count each student's enrollments, including students with none.
            {8, "Retrieve the student number (StdNo), first and last names, and the number of selected courses from the Student and Enrollment tables.", "",
             "SELECT S.StdNo, S.StdFirstName, S.StdLastName, COUNT(E.OfferNo) AS SelectedCourses FROM Student S LEFT JOIN Enrollment E ON S.StdNo = E.StdNo GROUP BY S.StdNo, S.StdFirstName, S.StdLastName;"},
            // Query 9: Display the three highest-paid faculty members.
            {9, "Retrieve the first and last names of professors, along with their salaries, for the top three highest-paid professors from the Faculty table.", "",
             "SELECT FacFirstName, FacLastName, FacSalary FROM Faculty ORDER BY FacSalary DESC LIMIT 3;"},
            // Query 10: Insert Alice Smith, then display the Student table.
            {10, "Insert a junior CS student named ALICE SMITH from TOPEKA, KS, Zip 66610-1234, with student number 888-88-8888 and a GPA of 3.85 into the Student table. Then display the updated table using SELECT * FROM Student.",
             "INSERT INTO Student (StdNo, StdFirstName, StdLastName, StdCity, StdState, StdZip, StdMajor, StdClass, StdGPA) VALUES ('888-88-8888', 'ALICE', 'SMITH', 'TOPEKA', 'KS', '66610-1234', 'CS', 'JR', 3.85);",
             "SELECT * FROM Student;"},
            // Query 11: Find students who have no matching enrollment record.
            {11, "Retrieve all student information from the Student table for students who do not have any enrollment records in the Enrollment table.", "",
             "SELECT * FROM Student S WHERE NOT EXISTS (SELECT 1 FROM Enrollment E WHERE E.StdNo = S.StdNo);"},
            // Query 12: Update Bob Norbert's address, then display Student.
            {12, "Student BOB NORBERT has moved to Overland Park, Kansas (KS). Update the StdCity and StdZip fields in the Student table to reflect this change, and then display the updated table using SELECT * FROM Student.",
             "UPDATE Student SET StdCity = 'OVERLAND PARK', StdState = 'KS', StdZip = '66204' WHERE StdNo = '124-56-7890';",
             "SELECT * FROM Student;"}
        };

        // Execute each query in its numbered order.
        for (size_t i = 0; i < queries.size(); ++i) {
            // Print the query number and its original assignment description.
            std::cout << "\n" << queries[i].number << ". "
                      << queries[i].description << "\n";

            // Some queries require an INSERT or UPDATE before their SELECT.
            if (!queries[i].preUpdateSql.empty()) {
                // Execute the optional data-changing command through the Facade.
                db.sqlCommand(queries[i].preUpdateSql);
            }
            // Execute the SELECT command and let the Facade print its results.
            db.sqlCommand(queries[i].selectSql);
        }
    }
};

// Block Attribution: Main Driver Routine
// Source / Authorship: Updated to initialize the Assignment 8 application.
// Description: Defines the MySQL connection settings, creates the Facade and
//              application objects, loads the CSV data, and runs all 12 queries.
int main(int argc, char* argv[]) {
    // Address of the KU EECS MySQL server.
    const std::string DB_HOST = "tcp://mysql.eecs.ku.edu:3306";
    // Replace this placeholder with the assigned MySQL username.
    const std::string DB_USER = "348f26_i415k377";
    // Replace this placeholder with the assigned database/schema name.
    const std::string DB_SCHEMA = "348f26_i415k377";

    // Require the password as a command-line argument.
    if (argc < 2) {
        // Print the expected command format if no password was supplied.
        std::cerr << "Usage: " << argv[0] << " PJ5ki5N3mqAz\n";
        // Stop before attempting a database connection.
        return 1;
    }

    // Read the password supplied when launching the executable.
    const std::string dbPass = argv[1];

    // Catch database and application errors so the program exits cleanly.
    try {
        // Create the Facade; it connects automatically on the first SQL command.
        DatabaseConnection db(DB_HOST, DB_USER, dbPass, DB_SCHEMA);
        // Give the application access to the database Facade.
        UniversityDatabaseApp app(db);

        // Create the tables and populate them from the five CSV files.
        app.initializeTables();
        // Run and display the results of all 12 assignment queries.
        app.runAllQueries();
    }
    // Handle errors reported by MySQL Connector/C++.
    catch (const sql::SQLException& error) {
        // Display the MySQL error code and diagnostic message.
        std::cerr << "MySQL Error (" << error.getErrorCode() << "): "
                  << error.what() << "\n";
        // Return a nonzero status to indicate that execution failed.
        return 1;
    }
    // Handle file, CSV-format, and other standard application errors.
    catch (const std::exception& error) {
        // Display the application error message.
        std::cerr << "Application Error: " << error.what() << "\n";
        return 1;
        // Return a nonzero status to indicate that execution failed.
    }

    // Return zero when initialization and all queries complete successfully.
    return 0;
}
