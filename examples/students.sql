CREATE TABLE students (id INT PRIMARY KEY, name STRING, marks INT);
INSERT INTO students VALUES (1, 'Ravi', 72);
INSERT INTO students VALUES (2, 'Mira', 91);
INSERT INTO students VALUES (3, 'Lee', 55);
UPDATE students SET marks = 84 WHERE id = 1;
SELECT name, marks FROM students WHERE marks >= 60 ORDER BY marks DESC;
SELECT COUNT(*), SUM(marks), AVG(marks), MIN(marks), MAX(marks) FROM students WHERE marks >= 60;
DELETE FROM students WHERE id = 3;
SELECT * FROM students ORDER BY id;
