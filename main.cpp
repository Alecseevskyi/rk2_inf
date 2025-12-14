#include <iostream>
#include <string>
#include <vector>
#include <iomanip>
#include <libpq-fe.h>

class Database {
private:
    PGconn* connection;
    
public:
    // Конструктор с подключением
    Database(const std::string& host, const std::string& port,
             const std::string& dbname, const std::string& user,
             const std::string& password) {
        
        std::string connStr = "host=" + host + " port=" + port +
                             " dbname=" + dbname + " user=" + user +
                             " password=" + password;
        
        connection = PQconnectdb(connStr.c_str());
        
        if (PQstatus(connection) != CONNECTION_OK) {
            std::cerr << "Ошибка подключения к базе данных: " 
                     << PQerrorMessage(connection) << std::endl;
            PQfinish(connection);
            exit(1);
        }
        
        std::cout << "✓ Успешное подключение к PostgreSQL" << std::endl;
    }
    
    // Деструктор
    ~Database() {
        PQfinish(connection);
    }
    
    // Выполнить SQL команду (без возврата результатов)
    bool execute(const std::string& sql) {
        PGresult* result = PQexec(connection, sql.c_str());
        
        if (PQresultStatus(result) != PGRES_COMMAND_OK) {
            std::cerr << "Ошибка выполнения SQL: " << PQerrorMessage(connection) << std::endl;
            PQclear(result);
            return false;
        }
        
        PQclear(result);
        return true;
    }
    
    // Выполнить SQL запрос (с возвратом результатов)
    std::vector<std::vector<std::string>> query(const std::string& sql) {
        std::vector<std::vector<std::string>> results;
        
        PGresult* result = PQexec(connection, sql.c_str());
        
        if (PQresultStatus(result) == PGRES_TUPLES_OK) {
            int rowCount = PQntuples(result);
            int colCount = PQnfields(result);
            
            // Заголовки столбцов
            std::vector<std::string> headers;
            for (int i = 0; i < colCount; i++) {
                headers.push_back(PQfname(result, i));
            }
            results.push_back(headers);
            
            // Данные
            for (int i = 0; i < rowCount; i++) {
                std::vector<std::string> row;
                for (int j = 0; j < colCount; j++) {
                    char* value = PQgetvalue(result, i, j);
                    row.push_back(value ? std::string(value) : "NULL");
                }
                results.push_back(row);
            }
        } else {
            std::cerr << "Ошибка запроса: " << PQerrorMessage(connection) << std::endl;
        }
        
        PQclear(result);
        return results;
    }
    
    // Печать таблицы
    void printTable(const std::string& title, const std::vector<std::vector<std::string>>& data) {
        std::cout << "\n" << std::string(60, '=') << std::endl;
        std::cout << " " << title << std::endl;
        std::cout << std::string(60, '=') << std::endl;
        
        if (data.empty() || data.size() == 1) {
            std::cout << "Нет данных для отображения" << std::endl;
            return;
        }
        
        // Определяем ширину столбцов
        std::vector<size_t> colWidths(data[0].size(), 0);
        for (const auto& row : data) {
            for (size_t i = 0; i < row.size(); i++) {
                colWidths[i] = std::max(colWidths[i], row[i].length());
            }
        }
        
        // Заголовки
        std::cout << std::left;
        for (size_t i = 0; i < data[0].size(); i++) {
            std::cout << std::setw(colWidths[i] + 2) << data[0][i];
        }
        std::cout << std::endl << std::string(60, '-') << std::endl;
        
        // Данные
        for (size_t i = 1; i < data.size(); i++) {
            for (size_t j = 0; j < data[i].size(); j++) {
                std::cout << std::setw(colWidths[j] + 2) << data[i][j];
            }
std::cout << std::endl;
        }
    }
    
    // Проверка соединения
    bool isConnected() const {
        return PQstatus(connection) == CONNECTION_OK;
    }
};


int main() {
    std::cout << "Система управления бд\n" << std::endl;
    
    // Параметры подключения 
    std::string host = "localhost";
    std::string port = "5432";
    std::string dbname = "university_db";
    std::string user = "postgres";
    std::string password = "1234567890"; 
    
    // Подключаемся к базе данных
    Database db(host, port, dbname, user, password);
    
    if (!db.isConnected()) {
        std::cerr << "Не удалось подключиться к базе данных!" << std::endl;
        return 1;
    }
    
    // 1. Выводим всех студентов
    auto students = db.query("SELECT id, name, group_name FROM students ORDER BY id");
    db.printTable("1. СПИСОК СТУДЕНТОВ", students);
    
    // 2. Средние баллы через представление
    auto avgGrades = db.query("SELECT name, group_name, average_grade FROM student_average_grades ORDER BY average_grade DESC");
    db.printTable("2. СРЕДНИЕ БАЛЛЫ СТУДЕНТОВ", avgGrades);
    
    // 3. Находим 5 одногруппников студента с id=3
    auto classmates = db.query(
        "WITH student_list AS ("
        "  SELECT id, name, ROW_NUMBER() OVER (ORDER BY id) as row_num "
        "  FROM students WHERE group_name = 'ИТ-101'"
        ")"
        "SELECT id, name FROM student_list "
        "WHERE row_num BETWEEN 1 AND 6 AND id != 3 "
        "ORDER BY id LIMIT 5"
    );
    db.printTable("3. 5 ОДНОГРУППНИКОВ СТУДЕНТА ID=3", classmates);
    
    // 4. Средний балл по предмету "Информатика"
    auto informaticsAvg = db.query(
        "SELECT 'Информатика' as предмет, "
        "ROUND(AVG(grade)::numeric, 2) as средний_балл, "
        "COUNT(*) as количество_оценок "
        "FROM grades "
        "WHERE subject_id = (SELECT id FROM subjects WHERE name = 'Информатика')"
    );
    db.printTable("4. СРЕДНИЙ БАЛЛ ПО ИНФОРМАТИКЕ", informaticsAvg);
    
    // 5. Полнотекстовый поиск по заметкам
    auto searchResults = db.query(
        "SELECT s.name as студент, n.text as заметка "
        "FROM notes n "
        "JOIN students s ON n.student_id = s.id "
        "WHERE n.text_tsvector @@ to_tsquery('russian', 'информатика')"
    );
    db.printTable("5. ПОЛНОТЕКСТОВЫЙ ПОИСК: ИНФОРМАТИКА", searchResults);
    
    // 6. Транзакция: добавление нового студента
    std::cout << "\n" << std::string(60, '=') << std::endl;
    std::cout << " 6. ТРАНЗАКЦИЯ: ДОБАВЛЕНИЕ НОВОГО СТУДЕНТА" << std::endl;
    std::cout << std::string(60, '=') << std::endl;
    
    // Начинаем транзакцию
    db.execute("BEGIN");
    
    // Добавляем студента
    db.execute("INSERT INTO students (name, group_name) VALUES ('Новый Студент', 'ИТ-101')");
    
    // Получаем его ID
    auto newStudent = db.query("SELECT id FROM students WHERE name = 'Новый Студент' ORDER BY id DESC LIMIT 1");
    
    if (newStudent.size() > 1) {
        std::string studentId = newStudent[1][0]; // [1] потому что [0] - заголовок
        
        // Добавляем оценки
        db.execute("INSERT INTO grades (student_id, subject_id, grade) VALUES (" + 
                  studentId + ", 1, 4)");
        db.execute("INSERT INTO grades (student_id, subject_id, grade) VALUES (" + 
                  studentId + ", 2, 5)");
        db.execute("INSERT INTO grades (student_id, subject_id, grade) VALUES (" + 
                  studentId + ", 3, 3)");
        
        // Добавляем заметку
        db.execute("INSERT INTO notes (student_id, text) VALUES (" + 
                  studentId + ", 'Новый студент, нуждается в адаптации')");
        
        std::cout << "✓ Студент добавлен с ID: " << studentId << std::endl;
    }
    
    // Завершаем транзакцию
    db.execute("COMMIT");
    
    // 7. Обновление посещаемости через транзакцию

std::cout << "\n" << std::string(60, '=') << std::endl;
    std::cout << " 7. ОБНОВЛЕНИЕ ПОСЕЩАЕМОСТИ" << std::endl;
    std::cout << std::string(60, '=') << std::endl;
    
    db.execute("BEGIN");
    db.execute("INSERT INTO attendance (student_id, date, status) "
               "VALUES (1, '2024-03-03', 'присутствовал')");
    db.execute("COMMIT");
    std::cout << "✓ Посещаемость обновлена" << std::endl;
    
    // 8. Использование SQL функции
    std::cout << "\n" << std::string(60, '=') << std::endl;
    std::cout << " 8. ИСПОЛЬЗОВАНИЕ SQL ФУНКЦИИ" << std::endl;
    std::cout << std::string(60, '=') << std::endl;
    
    auto funcResult = db.query("SELECT add_student_with_data('Тестовый', 'ИТ-101', 5, 4, 4)");
    if (!funcResult.empty()) {
        std::cout << "✓ Студент добавлен через функцию с ID: " << funcResult[1][0] << std::endl;
    }
    
    // 9. Финальная статистика
    auto finalStats = db.query(
        "SELECT "
        "COUNT(DISTINCT s.id) as всего_студентов, "
        "COUNT(g.id) as всего_оценок, "
        "ROUND(AVG(g.grade)::numeric, 2) as общий_средний_балл, "
        "COUNT(DISTINCT n.id) as всего_заметок "
        "FROM students s "
        "LEFT JOIN grades g ON s.id = g.student_id "
        "LEFT JOIN notes n ON s.id = n.student_id"
    );
    
    db.printTable("ИТОГОВАЯ СТАТИСТИКА БАЗЫ ДАННЫХ", finalStats);
    
    std::cout << "\n" << std::string(60, '=') << std::endl;
    std::cout << " ПРОГРАММА УСПЕШНО ВЫПОЛНЕНА!" << std::endl;
    std::cout << std::string(60, '=') << std::endl;
    
    return 0;
}