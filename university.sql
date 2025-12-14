-- Удаление таблиц (если существуют)
DROP TABLE IF EXISTS notes CASCADE;
DROP TABLE IF EXISTS attendance CASCADE;
DROP TABLE IF EXISTS grades CASCADE;
DROP TABLE IF EXISTS subjects CASCADE;
DROP TABLE IF EXISTS students CASCADE;

-- 1. Таблица студентов
CREATE TABLE students (
    id SERIAL PRIMARY KEY,
    name VARCHAR(100) NOT NULL,
    group_name VARCHAR(20) NOT NULL
);

-- 2. Таблица предметов
CREATE TABLE subjects (
    id SERIAL PRIMARY KEY,
    name VARCHAR(100) NOT NULL UNIQUE
);

-- 3. Таблица оценок
CREATE TABLE grades (
    id SERIAL PRIMARY KEY,
    student_id INTEGER NOT NULL REFERENCES students(id) ON DELETE CASCADE,
    subject_id INTEGER NOT NULL REFERENCES subjects(id) ON DELETE CASCADE,
    grade INTEGER NOT NULL CHECK (grade >= 2 AND grade <= 5),
    created_date TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- 4. Таблица посещаемости
CREATE TABLE attendance (
    id SERIAL PRIMARY KEY,
    student_id INTEGER NOT NULL REFERENCES students(id) ON DELETE CASCADE,
    date DATE NOT NULL,
    status VARCHAR(20) NOT NULL CHECK (status IN ('присутствовал', 'отсутствовал', 'опоздал'))
);

-- 5. Таблица заметок
CREATE TABLE notes (
    id SERIAL PRIMARY KEY,
    student_id INTEGER NOT NULL REFERENCES students(id) ON DELETE CASCADE,
    text TEXT NOT NULL,
    created_date TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Заполнение


-- Добавляем студентов
INSERT INTO students (name, group_name) VALUES
('Иванов Иван Иванович', 'ИТ-101'),
('Петров Петр Петрович', 'ИТ-101'),
('Сидорова Анна Сергеевна', 'ИТ-101'),
('Козлов Алексей Дмитриевич', 'ИТ-101'),
('Николаева Мария Викторовна', 'ИТ-101'),
('Смирнов Дмитрий Алексеевич', 'ИТ-101');

-- Добавляем предметы
INSERT INTO subjects (name) VALUES
('Математический анализ'),
('Аналитическая геометрия'),
('Информатика');

-- Добавляем оценки
INSERT INTO grades (student_id, subject_id, grade) VALUES
-- Студент 1
(1, 1, 5), (1, 2, 4), (1, 3, 5),
-- Студент 2
(2, 1, 3), (2, 2, 4), (2, 3, 3),
-- Студент 3
(3, 1, 4), (3, 2, 5), (3, 3, 4),
-- Студент 4
(4, 1, 5), (4, 2, 5), (4, 3, 5),
-- Студент 5
(5, 1, 4), (5, 2, 4), (5, 3, 4),
-- Студент 6
(6, 1, 3), (6, 2, 3), (6, 3, 4);

-- Добавляем посещаемость
INSERT INTO attendance (student_id, date, status) VALUES
(1, '2024-03-01', 'присутствовал'),
(2, '2024-03-01', 'отсутствовал'),
(3, '2024-03-01', 'присутствовал'),
(4, '2024-03-01', 'присутствовал'),
(5, '2024-03-01', 'присутствовал'),
(6, '2024-03-01', 'опоздал'),
(1, '2024-03-02', 'присутствовал'),
(2, '2024-03-02', 'присутствовал'),
(3, '2024-03-02', 'отсутствовал'),
(4, '2024-03-02', 'присутствовал'),
(5, '2024-03-02', 'присутствовал'),
(6, '2024-03-02', 'присутствовал');

-- Добавляем заметки
INSERT INTO notes (student_id, text) VALUES
(1, 'Любит информатику, проявляет активность на занятиях'),
(2, 'Нужна помощь по информатике, требует дополнительных консультаций'),
(3, 'Редко посещает занятия по информатике, успеваемость средняя'),
(4, 'Отличник по всем предметам, особенно силен в математическом анализе'),
(5, 'Хорошо работает в команде, проявляет лидерские качества'),
(6, 'Прогресс по информатике заметен, стал лучше понимать программирование');


-- Для быстрого поиска по группе
CREATE INDEX idx_students_group ON students(group_name);

-- Для ускорения запросов по оценкам
CREATE INDEX idx_grades_student ON grades(student_id);
CREATE INDEX idx_grades_subject ON grades(subject_id);

-- Для полнотекстового поиска по заметкам
ALTER TABLE notes ADD COLUMN text_tsvector tsvector;
UPDATE notes SET text_tsvector = to_tsvector('russian', text);
CREATE INDEX idx_notes_tsvector ON notes USING GIN(text_tsvector);

-- Триггер для автоматического обновления tsvector
CREATE OR REPLACE FUNCTION notes_tsvector_trigger() RETURNS trigger AS $$
BEGIN
    NEW.text_tsvector = to_tsvector('russian', NEW.text);
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE TRIGGER notes_tsvector_update 
BEFORE INSERT OR UPDATE ON notes 
FOR EACH ROW EXECUTE FUNCTION notes_tsvector_trigger();


-- Представление средних баллов студентов
CREATE OR REPLACE VIEW student_average_grades AS
SELECT 
    s.id,
    s.name,
    s.group_name,
    ROUND(AVG(g.grade)::numeric, 2) as average_grade,
    COUNT(g.id) as total_grades
FROM students s
LEFT JOIN grades g ON s.id = g.student_id
GROUP BY s.id, s.name, s.group_name;

-- Представление статистики посещаемости
CREATE OR REPLACE VIEW attendance_stats AS
SELECT 
    s.id,
    s.name,
    COUNT(a.id) as total_classes,
    SUM(CASE WHEN a.status = 'присутствовал' THEN 1 ELSE 0 END) as attended,
    SUM(CASE WHEN a.status = 'отсутствовал' THEN 1 ELSE 0 END) as absent
FROM students s
LEFT JOIN attendance a ON s.id = a.student_id
GROUP BY s.id, s.name;


-- Функция добавления нового студента с оценками
CREATE OR REPLACE FUNCTION add_student_with_data(
    p_name VARCHAR,
    p_group VARCHAR,
    p_math_grade INT,
    p_geometry_grade INT,
    p_informatics_grade INT
) RETURNS INTEGER AS $$
DECLARE
    new_student_id INTEGER;
BEGIN
    -- Добавляем студента
    INSERT INTO students (name, group_name) 
    VALUES (p_name, p_group)
    RETURNING id INTO new_student_id;
    
    -- Добавляем оценки по всем предметам
    INSERT INTO grades (student_id, subject_id, grade) VALUES
    (new_student_id, 1, p_math_grade),
    (new_student_id, 2, p_geometry_grade),
    (new_student_id, 3, p_informatics_grade);
    
    -- Добавляем начальную заметку
    INSERT INTO notes (student_id, text) VALUES
    (new_student_id, 'Новый студент добавлен в систему');
    
    RETURN new_student_id;
END;
$$ LANGUAGE plpgsql;


/*
-- 1. Все студенты
SELECT * FROM students ORDER BY id;

-- 2. Средние баллы через представление
SELECT * FROM student_average_grades ORDER BY average_grade DESC;

-- 3. Полнотекстовый поиск
SELECT s.name, n.text 
FROM notes n 
JOIN students s ON n.student_id = s.id
WHERE n.text_tsvector @@ to_tsquery('russian', 'информатика');

-- 4. Использование функции
SELECT add_student_with_data('Новиков Сергей', 'ИТ-101', 4, 5, 3);
*/