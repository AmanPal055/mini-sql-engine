CREATE TABLE scores (id INT, team TEXT, points INT);
INSERT INTO scores VALUES (1, 'blue', 12);
INSERT INTO scores VALUES (2, 'blue', 8);
CREATE INDEX ON scores(id);
BEGIN;
UPDATE scores SET points = 10 WHERE id = 2;
COMMIT;
EXPLAIN SELECT team, SUM(points) FROM scores WHERE id >= 1 GROUP BY team;
SELECT team, SUM(points) FROM scores WHERE id >= 1 GROUP BY team;
