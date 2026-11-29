BEGIN IMMEDIATE;
UPDATE talhoes SET latitude = -24.7307, longitude = -47.5383, localizacao = '-24.730700, -47.538300';
COMMIT;
SELECT codigo, nome, latitude, longitude FROM talhoes ORDER BY codigo;
