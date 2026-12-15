ЛР4. Вариант 10. Все команды выполняются в каталоге LR4.
Сборка Windows (MinGW, C++17):
g++ -std=c++17 -O2 -I. main.cpp -o lab.exe
.\lab.exe config.json
.\lab.exe blinn.json
.\lab.exe cook.json
Linux: вместо .\lab.exe используйте ./lab.exe
Для Visual Studio (Developer Command Prompt):
cl /EHsc /std:c++17 /utf-8 /I. main.cpp /Fe:lab.exe

Заголовки nlohmann/json включены. Вход: little-endian double, H, W, H×W глубин.
Результаты уже лежат рядом. Повторный запуск перезапишет соответствующие BMP и сетку.
config.json — Ламберт, OBJ. blinn.json — Фонг–Блинн, PLY. cook.json — Кук–Торренс, STL.
Модель и формат независимы. Меняйте расширение вместе с output.format.
Камера и свет задаются направлениями от объекта. Для обзора сбоку попробуйте [0.6,0.2,1].
Дополнительная проверка, отдельно от программы:
blender -b -P verify.py
python -m pip install PyQt5
python viewer.py
Щелчок меняет ракурс. viewer.py читает surface.obj и протокол check.json, который обновляет verify.py.
При изменении входных данных настройте центрирование просмотрщика под новый объект.
