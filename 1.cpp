#include <iostream>
#include <string>
#include <iomanip>
#include <vector>
#include <cstring>
#include <algorithm>
#include <postgresql/libpq-fe.h>

using namespace std;

// Функция для подсчета видимых символов (учитывая кириллицу)
int visibleLength(const string& str) {
    int length = 0;
    for (size_t i = 0; i < str.length(); i++) {
        // Кириллица в UTF-8 занимает 2 байта, но это 1 видимый символ
        if ((unsigned char)str[i] >= 0xC0) { // Проверка на начало кириллического символа
            i++; // Пропускаем второй байт UTF-8
            length++;
        } else {
            length++;
        }
    }
    return length;
}

// Функция для обрезки строки с учетом кириллицы
string truncateString(const string& str, int maxLength) {
    if (visibleLength(str) <= maxLength) return str;
    
    string result;
    int currentLength = 0;
    for (size_t i = 0; i < str.length(); i++) {
        if ((unsigned char)str[i] >= 0xC0) {
            if (currentLength + 1 <= maxLength - 3) {
                result += str[i];
                result += str[i+1];
                i++;
                currentLength++;
            } else {
                result += "...";
                break;
            }
        } else {
            if (currentLength < maxLength - 3) {
                result += str[i];
                currentLength++;
            } else {
                result += "...";
                break;
            }
        }
    }
    return result;
}

class SimpleWarehouseDB {
private:
    PGconn* connection;

public:
    SimpleWarehouseDB(const string& conninfo) {
        connection = PQconnectdb(conninfo.c_str());
        if (PQstatus(connection) != CONNECTION_OK) {
            cerr << "Ошибка подключения к БД: " << PQerrorMessage(connection) << endl;
            PQfinish(connection);
            connection = nullptr;
        }
    }

    ~SimpleWarehouseDB() {
        if (connection) {
            PQfinish(connection);
        }
    }

    bool isConnected() const {
        return connection != nullptr && PQstatus(connection) == CONNECTION_OK;
    }

    void printQueryResults(const string& query, const string& title = "") {
        if (!isConnected()) {
            cerr << "Нет подключения к БД" << endl;
            return;
        }

        if (!title.empty()) {
            cout << "\n" << title << endl;
        }

        PGresult* res = PQexec(connection, query.c_str());
        if (PQresultStatus(res) != PGRES_TUPLES_OK) {
            cerr << "Ошибка запроса: " << PQerrorMessage(connection) << endl;
            PQclear(res);
            return;
        }

        int rows = PQntuples(res);
        int cols = PQnfields(res);

        if (rows == 0) {
            cout << "Нет данных" << endl;
            PQclear(res);
            return;
        }

        // Определяем ширину столбцов с учетом кириллицы
        vector<int> colWidths(cols, 0);
        vector<vector<string>> data(rows, vector<string>(cols));
        
        // Сначала собираем все данные и определяем максимальные длины
        for (int j = 0; j < cols; j++) {
            // Ширина заголовка
            string header = PQfname(res, j);
            colWidths[j] = visibleLength(header);
            
            for (int i = 0; i < rows; i++) {
                string value = PQgetvalue(res, i, j) ? PQgetvalue(res, i, j) : "";
                data[i][j] = value;
                int len = visibleLength(value);
                if (len > colWidths[j]) colWidths[j] = len;
            }
            
            // Добавляем отступы и ограничиваем максимальную ширину
            colWidths[j] += 2; // Отступы по бокам
            if (colWidths[j] > 40) colWidths[j] = 40; // Максимальная ширина
        }

        // Выводим верхнюю границу таблицы
        cout << "┌";
        for (int j = 0; j < cols; j++) {
            for (int k = 0; k < colWidths[j]; k++) cout << "─";
            if (j < cols-1) cout << "┬";
        }
        cout << "┐" << endl;
        
        // Выводим заголовки
        cout << "│";
        for (int j = 0; j < cols; j++) {
            string header = PQfname(res, j);
            int visibleLen = visibleLength(header);
            int spaces = colWidths[j] - visibleLen;
            int leftSpaces = spaces / 2;
            int rightSpaces = spaces - leftSpaces;
            
            cout << string(leftSpaces, ' ') << header << string(rightSpaces, ' ') << "│";
        }
        cout << endl;
        
        // Выводим разделитель заголовков
        cout << "├";
        for (int j = 0; j < cols; j++) {
            for (int k = 0; k < colWidths[j]; k++) cout << "─";
            if (j < cols-1) cout << "┼";
        }
        cout << "┤" << endl;

        // Выводим данные
        for (int i = 0; i < rows; i++) {
            cout << "│";
            for (int j = 0; j < cols; j++) {
                string value = data[i][j];
                int visibleLen = visibleLength(value);
                
                // Обрезаем если слишком длинное
                if (visibleLen > colWidths[j] - 2) {
                    value = truncateString(value, colWidths[j] - 2);
                    visibleLen = visibleLength(value);
                }
                
                int spaces = colWidths[j] - visibleLen;
                cout << " " << value << string(spaces - 1, ' ') << "│";
            }
            cout << endl;
        }
        
        // Выводим нижнюю границу таблицы
        cout << "└";
        for (int j = 0; j < cols; j++) {
            for (int k = 0; k < colWidths[j]; k++) cout << "─";
            if (j < cols-1) cout << "┴";
        }
        cout << "┘" << endl;

        cout << "Записей: " << rows << endl;
        PQclear(res);
    }
    // 1. Все продукты с категориями (JOIN)
    void showAllProducts() {
        string query = 
            "SELECT p.name as Продукт, c.name as Категория, "
            "p.quantity as Количество, p.price as Цена "
            "FROM products p "
            "JOIN categories c ON p.category_id = c.category_id "
            "ORDER BY c.name, p.name";
        printQueryResults(query, "1. Все продукты с категориями (JOIN):");
    }

    // 2. Общая стоимость запасов (агрегатная функция SUM)
    void showTotalValue() {
        string query = 
            "SELECT COUNT(*) as ВсегоПродуктов, "
            "SUM(quantity) as ОбщееКоличество, "
            "ROUND(SUM(quantity * price), 2) as ОбщаяСтоимость "
            "FROM products";
        printQueryResults(query, "2. Общая статистика (агрегатные функции):");
    }

    // 3. Продукты с низким запасом (WHERE)
    void showLowStock() {
        string query = 
            "SELECT name as Продукт, quantity as Количество, price as Цена "
            "FROM products "
            "WHERE quantity < 100 "
            "ORDER BY quantity";
        printQueryResults(query, "3. Продукты с низким запасом (< 100, WHERE):");
    }

    // 4. Поставки от поставщиков (JOIN 3 таблиц)
    void showSuppliersDeliveries() {
        string query = 
            "SELECT s.name as Поставщик, p.name as Продукт, "
            "o.quantity as Количество, o.operation_date::date as Дата, "
            "e.full_name as Сотрудник "
            "FROM operations o "
            "JOIN suppliers s ON o.supplier_id = s.supplier_id "
            "JOIN products p ON o.product_id = p.product_id "
            "JOIN employees e ON o.employee_id = e.employee_id "
            "WHERE o.operation_type = 'INCOME' "
            "ORDER BY o.operation_date DESC";
        printQueryResults(query, "4. Поставки от поставщиков (JOIN 3 таблиц):");
    }

    // 5. Статистика по категориям (GROUP BY)
    void showCategoryStats() {
        string query = 
            "SELECT c.name as Категория, "
            "COUNT(p.product_id) as КоличествоПродуктов, "
            "SUM(p.quantity) as ОбщееКоличество, "
            "ROUND(SUM(p.quantity * p.price), 2) as ОбщаяСтоимость "
            "FROM categories c "
            "LEFT JOIN products p ON c.category_id = p.category_id "
            "GROUP BY c.category_id, c.name "
            "ORDER BY ОбщаяСтоимость DESC";
        printQueryResults(query, "5. Статистика по категориям (GROUP BY):");
    }

    // 6. Операции за сегодня (WHERE с датой)
    void showTodayOperations() {
        string query = 
            "SELECT TO_CHAR(o.operation_date, 'HH24:MI') as Время, "
            "p.name as Продукт, o.operation_type as Тип, "
            "o.quantity as Количество, e.full_name as Сотрудник "
            "FROM operations o "
            "JOIN products p ON o.product_id = p.product_id "
            "JOIN employees e ON o.employee_id = e.employee_id "
            "WHERE o.operation_date::date = CURRENT_DATE "
            "ORDER BY o.operation_date";
        printQueryResults(query, "6. Операции за сегодня (WHERE с датой):");
    }

    // 7. Самые дорогие продукты (ORDER BY с LIMIT)
    void showTopExpensive() {
        string query = 
            "SELECT name as Продукт, price as Цена, quantity as Количество "
            "FROM products "
            "ORDER BY price DESC "
            "LIMIT 3";
        printQueryResults(query, "7. 3 самых дорогих продукта (ORDER BY LIMIT):");
    }

    // 8. Активность сотрудников (GROUP BY, COUNT)
    void showEmployeeStats() {
        string query = 
            "SELECT e.full_name as Сотрудник, e.position as Должность, "
            "COUNT(o.operation_id) as Операций, "
            "SUM(o.quantity) as ВсегоТовара "
            "FROM employees e "
            "LEFT JOIN operations o ON e.employee_id = o.employee_id "
            "GROUP BY e.employee_id, e.full_name, e.position "
            "ORDER BY Операций DESC";
        printQueryResults(query, "8. Активность сотрудников (GROUP BY, COUNT):");
    }

    // 9. Поиск дубликатов (GROUP BY, HAVING)
    void findDuplicates() {
        string query = 
            "SELECT p.name as Продукт, o.operation_date::date as Дата, "
            "COUNT(*) as Повторений "
            "FROM operations o "
            "JOIN products p ON o.product_id = p.product_id "
            "GROUP BY p.name, o.operation_date::date "
            "HAVING COUNT(*) > 1 "
            "ORDER BY Повторений DESC";
        printQueryResults(query, "9. Поиск дубликатов операций (GROUP BY HAVING):");
    }

    // 10. Детальная информация с подзапросом
    void showProductDetails() {
        string query = 
            "SELECT p.name as Продукт, p.quantity as Остаток, p.price as Цена, "
            "COALESCE((SELECT SUM(quantity) FROM operations WHERE product_id = p.product_id AND operation_type = 'INCOME'), 0) as Приход, "
            "COALESCE((SELECT SUM(quantity) FROM operations WHERE product_id = p.product_id AND operation_type = 'OUTCOME'), 0) as Расход "
            "FROM products p "
            "WHERE p.quantity > 0 "
            "ORDER BY p.name";
        printQueryResults(query, "10. Детальная информация о продуктах (подзапросы):");
    }
};

int main() {
    setlocale(LC_ALL, "ru_RU.UTF-8");
    
    string conninfo = "host=localhost dbname=simple_warehouse user=postgres password=postgres port=5432";
    cout << "   СИСТЕМА УПРАВЛЕНИЯ СКЛАДОМ" << endl;
    
    SimpleWarehouseDB db(conninfo);
    
    if (db.isConnected()) {
        cout << "Подключение к PostgreSQL успешно!\n" << endl;
        
        db.showAllProducts();
        db.showTotalValue();
        db.showLowStock();
        db.showSuppliersDeliveries();
        db.showCategoryStats();
        db.showTodayOperations();
        db.showTopExpensive();
        db.showEmployeeStats();
        db.findDuplicates();
        db.showProductDetails();
        
        cout << "   РАБОТА ВЫПОЛНЕНА УСПЕШНО!" << endl;
        
    } else {
        cerr << "Ошибка подключения!" << endl;
        return 1;
    }
    
    return 0;
}