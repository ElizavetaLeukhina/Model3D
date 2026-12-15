#include <GL/freeglut.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

struct Vertex {
    float x, y, z;
};

struct Mesh {
    int width = 0, height = 0;
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
    Vertex center{0, 0, 0};
    float extent = 1.0f;
};

Mesh mesh;
float rotationX = 25.0f;
float rotationY = -20.0f;
float zoom = 4.0f;
bool wireframe = false;

// Заголовок .dat: два double (Height, Width), затем Height*Width double.
Mesh readDepthMap(const std::string& filename) {
    std::ifstream input(filename, std::ios::binary | std::ios::ate);
    if (!input) throw std::runtime_error("Cannot open: " + filename);

    const std::streamoff fileSize = input.tellg();
    input.seekg(0, std::ios::beg);
    double heightValue = 0.0, widthValue = 0.0;
    input.read(reinterpret_cast<char*>(&heightValue), sizeof(double));
    input.read(reinterpret_cast<char*>(&widthValue), sizeof(double));

    // Проверяем, что размеры целые и разумные.
    if (!std::isfinite(heightValue) || !std::isfinite(widthValue) ||
        heightValue < 2 || widthValue < 2 ||
        heightValue > 20000 || widthValue > 20000 ||
        std::floor(heightValue) != heightValue ||
        std::floor(widthValue) != widthValue) {
        throw std::runtime_error("Invalid depth map dimensions");
    }

    Mesh result;
    result.height = static_cast<int>(heightValue);
    result.width = static_cast<int>(widthValue);
    const size_t count = static_cast<size_t>(result.height) * result.width;
    const std::streamoff expectedSize = 2 * sizeof(double) +
        static_cast<std::streamoff>(count) * sizeof(double);
    if (fileSize != expectedSize) {
        throw std::runtime_error("Incorrect .dat file size");
    }

    std::vector<double> depth(count);
    input.read(reinterpret_cast<char*>(depth.data()),
               static_cast<std::streamsize>(count * sizeof(double)));
    if (!input) throw std::runtime_error("Cannot read depth values");

    // Индекс каждой точки в результирующем массиве вершин.
    // -1 означает, что глубина равна 0 (точка отсутствует).
    std::vector<int> vertexId(count, -1);
    float minX = std::numeric_limits<float>::max();
    float minY = minX, minZ = minX;
    float maxX = std::numeric_limits<float>::lowest();
    float maxY = maxX, maxZ = maxX;

    for (int row = 0; row < result.height; ++row) {
        for (int col = 0; col < result.width; ++col) {
            size_t position = static_cast<size_t>(row) * result.width + col;
            double z = depth[position];
            if (!std::isfinite(z) || z == 0.0) continue;

            // Точка (col, row) на карте превращается в вершину (x, y, z).
            Vertex point{static_cast<float>(col),
                         static_cast<float>(-row),
                         static_cast<float>(z)};
            vertexId[position] = static_cast<int>(result.vertices.size());
            result.vertices.push_back(point);
            minX = std::min(minX, point.x); maxX = std::max(maxX, point.x);
            minY = std::min(minY, point.y); maxY = std::max(maxY, point.y);
            minZ = std::min(minZ, point.z); maxZ = std::max(maxZ, point.z);
        }
    }
    if (result.vertices.empty()) throw std::runtime_error("No valid depth points");

    // Из каждой ячейки 2x2 создаём до двух треугольников.
    // Грани с отсутствующими точками не создаются.
    auto addTriangle = [&](int a, int b, int c) {
        if (a < 0 || b < 0 || c < 0) return;
        result.indices.push_back(static_cast<unsigned int>(a));
        result.indices.push_back(static_cast<unsigned int>(b));
        result.indices.push_back(static_cast<unsigned int>(c));
    };
    for (int row = 0; row + 1 < result.height; ++row) {
        for (int col = 0; col + 1 < result.width; ++col) {
            size_t p = static_cast<size_t>(row) * result.width + col;
            int a = vertexId[p];
            int b = vertexId[p + 1];
            int c = vertexId[p + result.width];
            int d = vertexId[p + result.width + 1];
            addTriangle(a, c, b);
            addTriangle(b, c, d);
        }
    }

    // Параметры автоподгонки модели в окне OpenGL.
    result.center = {(minX + maxX) / 2.0f,
                     (minY + maxY) / 2.0f,
                     (minZ + maxZ) / 2.0f};
    result.extent = std::max({maxX - minX, maxY - minY, maxZ - minZ, 1.0f});
    return result;
}

void exportObj(const Mesh& object, const std::string& filename) {
    std::ofstream output(filename);
    if (!output) throw std::runtime_error("Cannot create: " + filename);
    output << "# Depth map converted to Wavefront OBJ\n";
    output << "o DepthSurface\n";
    output << std::fixed << std::setprecision(6);

    for (const Vertex& p : object.vertices)
        output << "v " << p.x << ' ' << p.y << ' ' << p.z << '\n';

    // В OBJ нумерация вершин начинается с 1, а в C++ с 0.
    for (size_t i = 0; i < object.indices.size(); i += 3)
        output << "f " << object.indices[i] + 1 << ' '
                         << object.indices[i + 1] + 1 << ' '
                         << object.indices[i + 2] + 1 << '\n';
    if (!output) throw std::runtime_error("OBJ writing failed");
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glTranslatef(0.0f, 0.0f, -zoom);
    glRotatef(rotationX, 1.0f, 0.0f, 0.0f);
    glRotatef(rotationY, 0.0f, 1.0f, 0.0f);
    float scale = 2.5f / mesh.extent;
    glScalef(scale, scale, scale);
    glTranslatef(-mesh.center.x, -mesh.center.y, -mesh.center.z);

    glColor3f(0.38f, 0.77f, 0.92f);
    glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(3, GL_FLOAT, sizeof(Vertex), mesh.vertices.data());
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mesh.indices.size()),
                   GL_UNSIGNED_INT, mesh.indices.data());
    glDisableClientState(GL_VERTEX_ARRAY);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glutSwapBuffers();
}

void reshape(int width, int height) {
    if (height == 0) height = 1;
    glViewport(0, 0, width, height);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45.0, static_cast<double>(width) / height, 0.1, 100.0);
}

void keyboard(unsigned char key, int, int) {
    if (key == 27) glutLeaveMainLoop();
    if (key == 'w' || key == 'W') wireframe = !wireframe;
    if (key == '+' || key == '=') zoom = std::max(1.2f, zoom - 0.3f);
    if (key == '-' || key == '_') zoom = std::min(20.0f, zoom + 0.3f);
    if (key == 'r' || key == 'R') {
        rotationX = 25.0f; rotationY = -20.0f; zoom = 4.0f;
    }
    glutPostRedisplay();
}

void specialKeys(int key, int, int) {
    if (key == GLUT_KEY_LEFT) rotationY -= 5.0f;
    if (key == GLUT_KEY_RIGHT) rotationY += 5.0f;
    if (key == GLUT_KEY_UP) rotationX -= 5.0f;
    if (key == GLUT_KEY_DOWN) rotationX += 5.0f;
    glutPostRedisplay();
}

int main(int argc, char** argv) {
    // Файлы должны лежать в рабочем каталоге проекта Visual Studio.
    const std::string inputFile = argc > 1 ? argv[1] : "DepthMap_10.dat";
    std::string outputFile = inputFile;
    size_t dot = outputFile.find_last_of('.');
    if (dot != std::string::npos) outputFile.erase(dot);
    outputFile += ".obj";

    try {
        mesh = readDepthMap(inputFile);
        exportObj(mesh, outputFile);
        std::cout << "Input: " << inputFile << '\n';
        std::cout << "Size: " << mesh.width << " x " << mesh.height << '\n';
        std::cout << "Vertices: " << mesh.vertices.size() << '\n';
        std::cout << "Triangles: " << mesh.indices.size() / 3 << '\n';
        std::cout << "Saved: " << outputFile << '\n';
        std::cout << "Arrows: rotate; +/-: zoom; W: wireframe; R: reset; Esc: exit\n";

        glutInit(&argc, argv);
        glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
        glutInitWindowSize(1000, 750);
        glutCreateWindow("Lab 3 - Depth map - Variant 10");
        glEnable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glClearColor(0.10f, 0.12f, 0.16f, 1.0f);
        glutDisplayFunc(display);
        glutReshapeFunc(reshape);
        glutKeyboardFunc(keyboard);
        glutSpecialFunc(specialKeys);
        glutMainLoop();
    } catch (const std::exception& error) {
        std::cerr << "ERROR: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
