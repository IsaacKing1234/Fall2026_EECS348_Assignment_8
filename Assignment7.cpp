/* ============================================================================
 * Program Name: EECS 348 Assignment 7 - Object-Oriented MySQL Database Application
 * Brief Description: An object-oriented C++ program using MySQL Connector/C++
 *                    that connects to the EECS MySQL server, creates and
 *                    populates Course7, Faculty7, Student7, Offering7, and
 *                    Enrollment7 using batched multi-row inserts, and executes
 *                    all 12 required SQL queries via a reusable statement handle,
 *                    printing each query number, description, and formatted
 *                    ASCII result table to standard output.
 * Inputs: EECS MySQL server credentials (host mysql.eecs.ku.edu, user/database
 *         348f26_j219a139, and MySQL password) plus embedded table schemas
 *         and seed records from Assignment7SQLTables.
 * Output: Console output displaying each of the 12 query numbers, prompt
 *         descriptions, and aligned ASCII result tables.
 * Collaborators: None.
 * Other Sources:
 *   - ChatGPT (OpenAI): https://chatgpt.com
 *   - Claude (Anthropic): https://claude.ai
 * Author's Full Name: Joshua Assefa
 * Creation Date: 2026-12-01
 * Revision Date: 2026-12-01
 * 
 * Adjusted by: Isaac King
 * Adjustment Date: 12/08/2026 - 12/10/2026
 * 
 * ============================================================================
 */

#include <iostream>                       // Include standard input/output stream library for console tables
#include <iomanip>                        // Include I/O manipulators (std::setw, std::left) for table alignment
#include <string>                         // Include std::string for SQL statements and connection parameters
#include <vector>                         // Include std::vector for storing result rows, column widths, and queries
#include <memory>                         // Include std::unique_ptr for RAII management of MySQL pointers
#include <algorithm>                      // Include std::max for computing column display widths
#include <mysql_driver.h>                 // Include MySQL Connector/C++ driver header
#include <mysql_connection.h>             // Include MySQL Connector/C++ connection header
#include <cppconn/statement.h>            // Include MySQL Connector/C++ statement execution header
#include <cppconn/resultset.h>            // Include MySQL Connector/C++ result set header
#include <cppconn/resultset_metadata.h>   // Include MySQL Connector/C++ result set metadata header
#include <cppconn/exception.h>            // Include MySQL Connector/C++ SQL exception header

// ============================================================================
// Block Attribution: Class DatabaseConnection
// Source / Authorship: Combination of Claude (https://claude.ai) baseline and
//                      Joshua Assefa (refactored to reuse a persistent
//                      sql::Statement handle across all DDL/DML/SELECT calls)
// Description: Encapsulates the MySQL Connector/C++ driver, connection setup,
//              reusable SQL statement execution, and formatted ASCII table
//              rendering for SELECT result sets.
// ============================================================================
class DatabaseConnection {
private:
    std::string host;                        // Server URI (tcp://mysql.eecs.ku.edu:3306)
    std::string username;                    // MySQL account username (348f26_j219a139)
    std::string password;                    // MySQL account password
    std::string schemaName;                  // Target MySQL database name (348f26_j219a139)
    sql::mysql::MySQL_Driver* driver;        // Pointer to singleton MySQL Connector/C++ driver
    std::unique_ptr<sql::Connection> conn;   // RAII-managed active MySQL database connection
    std::unique_ptr<sql::Statement> stmt;    // Reusable RAII-managed SQL statement handle

    // Helper method to print a horizontal ASCII table border (+----+----+)
    void printDivider(const std::vector<size_t>& colWidths) const {
        std::cout << "+";                                           // Print left corner plus sign
        for (size_t i = 0; i < colWidths.size(); ++i) {             // Iterate over every column width
            std::cout << std::string(colWidths[i] + 2, '-') << "+"; // Print dashes plus column separator
        }
        std::cout << "\n";                                          // End border line
    }

public:
    // Parameterized constructor storing connection settings
    DatabaseConnection(const std::string& dbHost,
                       const std::string& dbUser,
                       const std::string& dbPass,
                       const std::string& dbSchema)
        : host(dbHost), username(dbUser), password(dbPass),
          schemaName(dbSchema), driver(nullptr), conn(nullptr), stmt(nullptr) {}

    // Establishes connection to the EECS MySQL server and initializes the reusable statement
    void connect() {
        driver = sql::mysql::get_mysql_driver_instance();           // Retrieve MySQL driver instance
        conn.reset(driver->connect(host, username, password));      // Open TCP connection to MySQL server
        conn->setSchema(schemaName);                                // Select student database schema
        stmt.reset(conn->createStatement());                        // Allocate one reusable statement handle
    }

    // Executes DDL (DROP/CREATE) or DML (INSERT/UPDATE) statements without result rows
    void executeUpdate(const std::string& sqlQuery) {
        stmt->execute(sqlQuery);                                    // Execute SQL command using shared handle
    }

    // Executes a SELECT query and renders the result set in a formatted ASCII table
    void executeQueryAndPrint(const std::string& sqlQuery) {
        std::unique_ptr<sql::ResultSet> res(stmt->executeQuery(sqlQuery)); // Execute SELECT on shared handle
        sql::ResultSetMetaData* meta = res->getMetaData();          // Fetch column metadata
        int numCols = static_cast<int>(meta->getColumnCount());     // Read total column count

        std::vector<std::string> headers(numCols);                  // Vector storing column labels
        std::vector<size_t> colWidths(numCols, 0);                  // Vector storing max width per column

        for (int c = 0; c < numCols; ++c) {                         // Loop through each result column
            headers[c] = meta->getColumnLabel(c + 1);               // Read 1-based column alias/name
            colWidths[c] = headers[c].size();                       // Initialize width with header length
        }

        std::vector<std::vector<std::string> > rows;                // 2D vector storing all result rows
        while (res->next()) {                                       // Advance cursor through every row
            std::vector<std::string> row(numCols);                  // Allocate row vector for current tuple
            for (int c = 0; c < numCols; ++c) {                     // Loop through all columns in row
                if (res->isNull(c + 1)) {                           // Check if SQL value is NULL
                    row[c] = "NULL";                                // Render NULL explicitly as text
                } else {                                            // Otherwise value is non-null
                    row[c] = res->getString(c + 1);                 // Retrieve column value as string
                }
                colWidths[c] = std::max(colWidths[c], row[c].size()); // Update max column width if wider
            }
            rows.push_back(row);                                    // Append formatted row to table buffer
        }

        printDivider(colWidths);                                    // Print top border of table
        std::cout << "|";                                           // Print leading pipe for header row
        for (int c = 0; c < numCols; ++c) {                         // Loop through column headers
            std::cout << " " << std::left << std::setw(static_cast<int>(colWidths[c]))
                      << headers[c] << " |";                        // Print padded header cell
        }
        std::cout << "\n";                                          // End header line
        printDivider(colWidths);                                    // Print separator below headers

        for (size_t r = 0; r < rows.size(); ++r) {                  // Loop through all buffered rows
            std::cout << "|";                                       // Print leading pipe for data row
            for (int c = 0; c < numCols; ++c) {                     // Loop through cells in current row
                std::cout << " " << std::left << std::setw(static_cast<int>(colWidths[c]))
                          << rows[r][c] << " |";                    // Print padded cell value
            }
            std::cout << "\n";                                      // End current data row
        }
        printDivider(colWidths);                                    // Print bottom border of table
        std::cout << rows.size() << " row(s) returned.\n\n";        // Print row count summary
    }
};

// ============================================================================
// Block Attribution: Struct QuerySpec & Class UniversityDatabaseApp
// Source / Authorship: Combination of Claude (https://claude.ai) baseline and
//                      Joshua Assefa (batched multi-row INSERTs, QuerySpec
//                      table-driven execution loop, DISTINCT Q4, NULL-safe
//                      NOT EXISTS Q11, and primary-key WHERE clause on Q12)
// Description: Defines a structured query descriptor and manages table setup
//              and execution of all 12 Assignment 7 database queries.
// ============================================================================
struct QuerySpec {
    int number;                 // Sequential query number (1 through 12)
    std::string description;    // Prompt description printed before the result table
    std::string preUpdateSql;   // Optional INSERT/UPDATE statement executed prior to SELECT
    std::string selectSql;      // SELECT query whose result set is printed in table format
};

class UniversityDatabaseApp {
private:
    DatabaseConnection& db; // Reference to active DatabaseConnection object

public:
    // Constructor binding the application controller to a DatabaseConnection
    explicit UniversityDatabaseApp(DatabaseConnection& connection) : db(connection) {}

    // Drops any existing *7 tables, recreates all five schemas, and batch-inserts seed rows
    void initializeTables() {
        db.executeUpdate("DROP TABLE IF EXISTS Enrollment7;"); // Drop Enrollment7 child table if present
        db.executeUpdate("DROP TABLE IF EXISTS Offering7;");   // Drop Offering7 child table if present
        db.executeUpdate("DROP TABLE IF EXISTS Student7;");    // Drop Student7 table if present
        db.executeUpdate("DROP TABLE IF EXISTS Faculty7;");    // Drop Faculty7 table if present
        db.executeUpdate("DROP TABLE IF EXISTS Course7;");     // Drop Course7 parent table if present

        // Create Course7 schema and insert all 7 course records in one multi-row round trip
        db.executeUpdate(
            "CREATE TABLE Course7 ("
            "CourseNo CHAR(6), CrsDesc VARCHAR(50), CrsUnits INTEGER, "
            "PRIMARY KEY (CourseNo));"
        );
        db.executeUpdate(
            "INSERT INTO Course7 VALUES "
            "('FIN300', 'FUNDAMENTALS OF FINANCE', 4),"               // Finance core course
            "('FIN450', 'PRINCIPLES OF INVESTMENTS', 4),"             // Investments course
            "('FIN480', 'CORPORATE FINANCE', 4),"                     // Corporate finance course
            "('IS320', 'FUNDAMENTALS OF BUSINESS PROGRAMMING', 4),"   // Intro IS programming course
            "('IS460', 'SYSTEMS ANALYSIS', 4),"                       // Senior IS systems analysis
            "('IS470', 'BUSINESS DATA COMMUNICATIONS', 4),"           // Senior IS networking course
            "('IS480', 'FUNDAMENTALS OF DATABASE MANAGEMENT', 4);"    // Senior IS database course
        );

        // Create Faculty7 schema and insert all 6 faculty records in one multi-row round trip
        db.executeUpdate(
            "CREATE TABLE Faculty7 ("
            "FacNo CHAR(11), FacFirstName VARCHAR(30), FacLastName VARCHAR(30), "
            "FacCity VARCHAR(30), FacState CHAR(2), FacDept CHAR(10), FacRank CHAR(4), "
            "FacSalary DECIMAL(10,2), FacSupervisor CHAR(11), FacHireDate DATE, "
            "FacZipCode CHAR(10), PRIMARY KEY (FacNo));"
        );
        db.executeUpdate(
            "INSERT INTO Faculty7 VALUES "
            "('543-21-0987', 'VICTORIA', 'EMMANUEL', 'BOTHELL', 'WA', 'MS', 'PROF', 120000.00, NULL, '2008-04-15', '98011-2242'),"         // MS chair/professor
            "('765-43-2109', 'NICKI', 'MACON', 'BELLEVUE', 'WA', 'FIN', 'PROF', 65000.00, NULL, '2009-04-11', '98015-9945'),"              // Finance professor
            "('654-32-1098', 'LEONARD', 'FIBON', 'SEATTLE', 'WA', 'MS', 'ASSC', 70000.00, '543-21-0987', '2006-05-01', '98121-0094'),"     // MS associate professor
            "('098-76-5432', 'LEONARD', 'VINCE', 'SEATTLE', 'WA', 'MS', 'ASST', 35000.00, '654-32-1098', '2007-04-10', '98111-9921'),"     // MS assistant professor
            "('876-54-3210', 'CRISTOPHER', 'COLAN', 'SEATTLE', 'WA', 'MS', 'ASST', 40000.00, '654-32-1098', '2011-03-01', '98114-1332'),"  // MS assistant prof & grad student
            "('987-65-4321', 'JULIA', 'MILLS', 'SEATTLE', 'WA', 'FIN', 'ASSC', 75000.00, '765-43-2109', '2012-03-15', '98114-9954');"      // Finance associate professor
        );

        // Create Student7 schema and insert all 11 student records in one multi-row round trip
        db.executeUpdate(
            "CREATE TABLE Student7 ("
            "StdNo CHAR(11), StdFirstName VARCHAR(50), StdLastName VARCHAR(50), "
            "StdCity VARCHAR(50), StdState CHAR(2), StdZip CHAR(10), "
            "StdMajor CHAR(6), StdClass CHAR(6), StdGPA DECIMAL(3,2) DEFAULT 0, "
            "PRIMARY KEY (StdNo));"
        );
        db.executeUpdate(
            "INSERT INTO Student7 (StdNo, StdFirstName, StdLastName, StdCity, StdState, StdMajor, StdClass, StdGPA, StdZip) VALUES "
            "('123-45-6789', 'HOMER', 'WELLS', 'SEATTLE', 'WA', 'IS', 'FR', 3.00, '98121-1111'),"        // Freshman IS student
            "('124-56-7890', 'BOB', 'NORBERT', 'BOTHELL', 'WA', 'FIN', 'JR', 2.70, '98011-2121'),"       // Junior FIN student (updated in Q12)
            "('234-56-7890', 'CANDY', 'KENDALL', 'TACOMA', 'WA', 'ACCT', 'JR', 3.50, '99042-3321'),"     // Junior ACCT student
            "('345-67-8901', 'WALLY', 'KENDALL', 'SEATTLE', 'WA', 'IS', 'SR', 2.80, '98123-1141'),"      // Senior IS student
            "('456-78-9012', 'JOE', 'ESTRADA', 'SEATTLE', 'WA', 'FIN', 'SR', 3.20, '98121-2333'),"       // Senior FIN student
            "('567-89-0123', 'MARIAH', 'DODGE', 'SEATTLE', 'WA', 'IS', 'JR', 3.60, '98114-0021'),"       // Junior IS student
            "('678-90-1234', 'TESS', 'DODGE', 'REDMOND', 'WA', 'ACCT', 'SO', 3.30, '98116-2344'),"       // Sophomore ACCT student
            "('789-01-2345', 'ROBERTO', 'MORALES', 'SEATTLE', 'WA', 'FIN', 'JR', 2.50, '98121-2212'),"   // Junior FIN student
            "('876-54-3210', 'CRISTOPHER', 'COLAN', 'SEATTLE', 'WA', 'IS', 'SR', 4.00, '98114-1332'),"   // Senior IS student & faculty
            "('890-12-3456', 'LUKE', 'BRAZZI', 'SEATTLE', 'WA', 'IS', 'SR', 2.20, '98116-0021'),"        // Senior IS student
            "('901-23-4567', 'WILLIAM', 'PILGRIM', 'BOTHELL', 'WA', 'IS', 'SO', 3.80, '98113-1885');"    // Sophomore IS student
        );

        // Create Offering7 schema and insert all 13 course offerings in one multi-row round trip
        db.executeUpdate(
            "CREATE TABLE Offering7 ("
            "OfferNo INTEGER, CourseNo CHAR(6), OffTerm CHAR(6), OffYear INTEGER, "
            "OffLocation VARCHAR(30), OffTime VARCHAR(10), FacNo CHAR(11), "
            "OffDays CHAR(6) DEFAULT 'MW', PRIMARY KEY (OfferNo));"
        );
        db.executeUpdate(
            "INSERT INTO Offering7 VALUES "
            "(1111, 'IS320', 'SUMMER', 2020, 'BLM302', '10:30:00', NULL, 'MW'),"            // Summer 2020 IS320 (unassigned)
            "(1234, 'IS320', 'FALL', 2019, 'BLM302', '10:30:00', '098-76-5432', 'MW'),"     // Fall 2019 IS320
            "(2222, 'IS460', 'SUMMER', 2019, 'BLM412', '13:30:00', NULL, 'TTH'),"           // Summer 2019 IS460
            "(3333, 'IS320', 'SPRING', 2020, 'BLM214', '08:30:00', '098-76-5432', 'MW'),"   // Spring 2020 IS320
            "(4321, 'IS320', 'FALL', 2019, 'BLM214', '15:30:00', '098-76-5432', 'TTH'),"    // Fall 2019 IS320
            "(4444, 'IS320', 'WINTER', 2020, 'BLM302', '15:30:00', '543-21-0987', 'TTH'),"  // Winter 2020 IS320
            "(5555, 'FIN300', 'WINTER', 2020, 'BLM207', '08:30:00', '765-43-2109', 'MW'),"  // Winter 2020 FIN300
            "(5678, 'IS480', 'WINTER', 2020, 'BLM302', '10:30:00', '987-65-4321', 'MW'),"   // Winter 2020 IS480
            "(5679, 'IS480', 'SPRING', 2020, 'BLM412', '15:30:00', '876-54-3210', 'TTH'),"  // Spring 2020 IS480
            "(6666, 'FIN450', 'WINTER', 2020, 'BLM212', '10:30:00', '987-65-4321', 'TTH')," // Winter 2020 FIN450
            "(7777, 'FIN480', 'SPRING', 2020, 'BLM305', '13:30:00', '765-43-2109', 'MW'),"  // Spring 2020 FIN480
            "(8888, 'IS320', 'SUMMER', 2020, 'BLM405', '13:30:00', '654-32-1098', 'MW'),"   // Summer 2020 IS320 (section 2)
            "(9876, 'IS460', 'SPRING', 2020, 'BLM307', '13:30:00', '654-32-1098', 'TTH');"  // Spring 2020 IS460
        );

        // Create Enrollment7 schema and insert all 38 enrollment records in one multi-row round trip
        db.executeUpdate(
            "CREATE TABLE Enrollment7 ("
            "OfferNo INTEGER, StdNo CHAR(11), EnrGrade DECIMAL(3,2), "
            "PRIMARY KEY (OfferNo, StdNo));"
        );
        db.executeUpdate(
            "INSERT INTO Enrollment7 VALUES "
            "(1234, '123-45-6789', 3.30),(1234, '234-56-7890', 3.50),(1234, '345-67-8901', 3.20)," // Offer 1234 rows 1-3
            "(1234, '456-78-9012', 3.10),(1234, '567-89-0123', 3.80),(1234, '678-90-1234', 3.40)," // Offer 1234 rows 4-6
            "(4321, '123-45-6789', 3.50),(4321, '124-56-7890', 3.20),(4321, '789-01-2345', 3.50)," // Offer 4321 rows 1-3
            "(4321, '876-54-3210', 3.10),(4321, '890-12-3456', 3.40),(4321, '901-23-4567', 3.10)," // Offer 4321 rows 4-6
            "(5555, '123-45-6789', 3.20),(5555, '124-56-7890', 2.70),"                             // Offer 5555 rows 1-2
            "(5678, '123-45-6789', 3.20),(5678, '234-56-7890', 2.80),(5678, '345-67-8901', 3.30)," // Offer 5678 rows 1-3
            "(5678, '456-78-9012', 3.40),(5678, '567-89-0123', 2.60),"                             // Offer 5678 rows 4-5
            "(5679, '123-45-6789', 2.00),(5679, '124-56-7890', 3.70),(5679, '678-90-1234', 3.30)," // Offer 5679 rows 1-3
            "(5679, '789-01-2345', 3.80),(5679, '890-12-3456', 2.90),(5679, '901-23-4567', 3.10)," // Offer 5679 rows 4-6
            "(6666, '234-56-7890', 3.10),(6666, '567-89-0123', 3.60),"                             // Offer 6666 rows 1-2
            "(7777, '876-54-3210', 3.40),(7777, '890-12-3456', 3.70),(7777, '901-23-4567', 3.40)," // Offer 7777 rows 1-3
            "(9876, '124-56-7890', 3.50),(9876, '234-56-7890', 3.20),(9876, '345-67-8901', 3.20)," // Offer 9876 rows 1-3
            "(9876, '456-78-9012', 3.40),(9876, '567-89-0123', 2.60),(9876, '678-90-1234', 3.30)," // Offer 9876 rows 4-6
            "(9876, '901-23-4567', 4.00),(1111, '901-23-4567', 0.00);"                             // Offer 9876 row 7 & Offer 1111
        );
    }

    // Executes all 12 queries from a structured query specification table
    void runAllQueries() {
        const std::vector<QuerySpec> queries = {
            {1,  "Retrieve all student information for those whose major is 'IS' from the Student table.", "",
                 "SELECT * FROM Student7 WHERE StdMajor = 'IS';"}, // Query 1: IS majors
            {2,  "Retrieve the student numbers (StdNo) of students who have enrolled in more than two courses from the Enrollment table.", "",
                 "SELECT StdNo FROM Enrollment7 GROUP BY StdNo HAVING COUNT(*) > 2;"}, // Query 2: >2 courses
            {3,  "List the first and last names of all professors from the Faculty table who have been employed for more than 15 years as of 2025, including those hired in 2010 or earlier.", "",
                 "SELECT FacFirstName, FacLastName FROM Faculty7 WHERE FacHireDate <= '2010-12-31';"}, // Query 3: Hired <= 2010
            {4,  "Retrieve all course numbers from the Offering table that were offered in Summer 2020.", "",
                 "SELECT DISTINCT CourseNo FROM Offering7 WHERE OffTerm = 'SUMMER' AND OffYear = 2020;"}, // Query 4: Distinct Summer 2020 courses
            {5,  "List the first and last names of all professors from the Faculty table who live in Zip code 98114.", "",
                 "SELECT FacFirstName, FacLastName FROM Faculty7 WHERE FacZipCode LIKE '98114%';"}, // Query 5: Zip 98114
            {6,  "Retrieve the second-highest GPA from the Student table.", "",
                 "SELECT MAX(StdGPA) AS SecondHighestGPA FROM Student7 WHERE StdGPA < (SELECT MAX(StdGPA) FROM Student7);"}, // Query 6: 2nd highest GPA
            {7,  "Retrieve the first and last names of individuals who appear in both the Student and Faculty tables.", "",
                 "SELECT S.StdFirstName, S.StdLastName FROM Student7 S INNER JOIN Faculty7 F ON S.StdNo = F.FacNo;"}, // Query 7: Student & Faculty overlap
            {8,  "Retrieve the student number (StdNo), first and last names, and the number of selected courses from the Student and Enrollment tables.", "",
                 "SELECT S.StdNo, S.StdFirstName, S.StdLastName, COUNT(E.OfferNo) AS SelectedCourses FROM Student7 S LEFT JOIN Enrollment7 E ON S.StdNo = E.StdNo GROUP BY S.StdNo, S.StdFirstName, S.StdLastName;"}, // Query 8: Course counts
            {9,  "Retrieve the first and last names of professors, along with their salaries, for the top three highest-paid professors from the Faculty table.", "",
                 "SELECT FacFirstName, FacLastName, FacSalary FROM Faculty7 ORDER BY FacSalary DESC LIMIT 3;"}, // Query 9: Top 3 salaries
            {10, "Insert a junior CS student named ALICE SMITH from TOPEKA, KS, Zip 66610-1234, with student number 888-88-8888 and a GPA of 3.85 into the Student table. Then display the updated table using SELECT * FROM Student.",
                 "INSERT INTO Student7 (StdNo, StdFirstName, StdLastName, StdCity, StdState, StdZip, StdMajor, StdClass, StdGPA) VALUES ('888-88-8888', 'ALICE', 'SMITH', 'TOPEKA', 'KS', '66610-1234', 'CS', 'JR', 3.85);", // Insert Alice Smith
                 "SELECT * FROM Student7;"}, // Query 10: Display updated Student7
            {11, "Retrieve all student information from the Student table for students who do not have any enrollment records in the Enrollment table.", "",
                 "SELECT * FROM Student7 S WHERE NOT EXISTS (SELECT 1 FROM Enrollment7 E WHERE E.StdNo = S.StdNo);"}, // Query 11: NULL-safe NOT EXISTS
            {12, "Student BOB NORBERT has moved to Overland Park, Kansas (KS). Update the StdCity and StdZip fields in the Student table to reflect this change, and then display the updated table using SELECT * FROM Student.",
                 "UPDATE Student7 SET StdCity = 'OVERLAND PARK', StdState = 'KS', StdZip = '66204' WHERE StdNo = '124-56-7890';", // Update by primary key StdNo
                 "SELECT * FROM Student7;"}  // Query 12: Display updated Student7
        };

        for (size_t i = 0; i < queries.size(); ++i) {                  // Loop through all 12 query specifications
            std::cout << queries[i].number << ". " << queries[i].description << "\n"; // Print query header line
            if (!queries[i].preUpdateSql.empty()) {                     // Check if query requires a DML modification first
                db.executeUpdate(queries[i].preUpdateSql);              // Execute INSERT or UPDATE statement
            }
            db.executeQueryAndPrint(queries[i].selectSql);              // Execute SELECT and print formatted table
        }
    }
};

// ============================================================================
// Block Attribution: Main Driver Routine
// Source / Authorship: Combination of Claude (https://claude.ai) baseline and
//                      Joshua Assefa (added runtime CLI password override and
//                      configured EECS MySQL credentials)
// Description: Configures connection credentials, instantiates DatabaseConnection
//              and UniversityDatabaseApp, initializes all *7 tables, and runs
//              all 12 queries with SQL exception handling.
// ============================================================================
int main(int argc, char* argv[]) {
    const std::string DB_HOST   = "tcp://mysql.eecs.ku.edu:3306"; // EECS MySQL server endpoint
    const std::string DB_USER   = "348f26_j219a139";              // EECS MySQL username
    const std::string DB_SCHEMA = "348f26_j219a139";              // EECS MySQL database name
    std::string dbPass          = "ujAHJpKAewhe";                 // EECS MySQL account password

    if (argc > 1) {                                               // Allow optional CLI password override
        dbPass = argv[1];                                         // Override password from command line if given
    }

    try {                                                         // Enter exception-guarded database workflow
        DatabaseConnection db(DB_HOST, DB_USER, dbPass, DB_SCHEMA); // Instantiate connection manager object
        db.connect();                                             // Connect to EECS MySQL database

        UniversityDatabaseApp app(db);                            // Instantiate Assignment 7 application object
        app.initializeTables();                                   // Create and batch-populate all five *7 tables
        app.runAllQueries();                                      // Execute and display Queries 1 through 12
    } catch (const sql::SQLException& e) {                        // Catch any MySQL Connector/C++ errors
        std::cerr << "MySQL Error (" << e.getErrorCode() << "): "
                  << e.what() << "\n";                            // Print diagnostic MySQL error message
        return 1;                                                 // Return non-zero exit code on failure
    }

    return 0;                                                     // Return 0 on successful completion
}