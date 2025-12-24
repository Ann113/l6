-- Создание базы данных
DROP DATABASE IF EXISTS simple_warehouse;
CREATE DATABASE simple_warehouse;

\c simple_warehouse;

-- 1. Категории продуктов
CREATE TABLE categories (
    category_id SERIAL PRIMARY KEY,
    name VARCHAR(100) NOT NULL UNIQUE
);

-- 2. Продукты
CREATE TABLE products (
    product_id SERIAL PRIMARY KEY,
    name VARCHAR(150) NOT NULL,
    category_id INT REFERENCES categories(category_id) ON DELETE CASCADE,
    quantity INT NOT NULL DEFAULT 0 CHECK (quantity >= 0),
    price DECIMAL(10, 2) NOT NULL CHECK (price > 0)
);

-- 3. Поставщики
CREATE TABLE suppliers (
    supplier_id SERIAL PRIMARY KEY,
    name VARCHAR(200) NOT NULL,
    phone VARCHAR(20)
);

-- 4. Сотрудники
CREATE TABLE employees (
    employee_id SERIAL PRIMARY KEY,
    full_name VARCHAR(100) NOT NULL,
    position VARCHAR(50) NOT NULL
);

-- 5. Операции (приход/расход)
CREATE TABLE operations (
    operation_id SERIAL PRIMARY KEY,
    product_id INT REFERENCES products(product_id) ON DELETE RESTRICT,
    supplier_id INT REFERENCES suppliers(supplier_id) ON DELETE SET NULL,
    employee_id INT REFERENCES employees(employee_id) ON DELETE RESTRICT,
    operation_date TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    quantity INT NOT NULL CHECK (quantity != 0),
    operation_type VARCHAR(20) CHECK (operation_type IN ('INCOME', 'OUTCOME')),
    total_price DECIMAL(10, 2) NOT NULL
);

-- Индексы
CREATE INDEX idx_products_category ON products(category_id);
CREATE INDEX idx_operations_product ON operations(product_id);
CREATE INDEX idx_operations_date ON operations(operation_date);

-- Заполнение данными
INSERT INTO categories (name) VALUES 
    ('Молочные продукты'),
    ('Мясные изделия'),
    ('Бакалея'),
    ('Напитки'),
    ('Овощи и фрукты');

INSERT INTO products (name, category_id, quantity, price) VALUES
    ('Молоко 3,2%', 1, 120, 85.50),
    ('Сыр Российский', 1, 45, 450.00),
    ('Колбаса Докторская', 2, 80, 320.00),
    ('Рис круглый', 3, 450, 120.00),
    ('Сок апельсиновый', 4, 95, 110.00),
    ('Картофель', 5, 850, 45.00);

INSERT INTO suppliers (name, phone) VALUES
    ('ООО "Молочный мир"', '+7-999-123-45-67'),
    ('АО "Мясной двор"', '+7-999-234-56-78'),
    ('ЗАО "Бакалейная лавка"', '+7-999-345-67-89');

INSERT INTO employees (full_name, position) VALUES
    ('Анна Смирнова', 'Кладовщик'),
    ('Борис Кузнецов', 'Старший кладовщик'),
    ('Виктор Попов', 'Менеджер склада');

INSERT INTO operations (product_id, supplier_id, employee_id, quantity, operation_type, total_price) VALUES
    (1, 1, 1, 100, 'INCOME', 8550.00),
    (3, 2, 2, 50, 'INCOME', 16000.00),
    (4, 3, 1, 200, 'INCOME', 24000.00),
    (1, NULL, 1, 30, 'OUTCOME', 2565.00),
    (3, NULL, 2, 20, 'OUTCOME', 6400.00),
    (6, NULL, 3, 150, 'OUTCOME', 6750.00);

-- Представление для удобства
CREATE VIEW warehouse_summary AS
SELECT 
    p.product_id,
    p.name as product_name,
    c.name as category,
    p.quantity as current_quantity,
    p.price as unit_price,
    (p.quantity * p.price) as total_value
FROM products p
JOIN categories c ON p.category_id = c.category_id;