# Vulkan Particle System

Многопоточное Vulkan-приложение с системой частиц, следующих за курсором.

## Возможности

- 3D-пространство с частицами, притягивающимися к курсору мыши
- Динамическое добавление/удаление частиц
- Многопоточность:
  - Отдельный поток логики
  - Пул потоков для параллельных вычислений
  - Compute shader для обновления частиц на GPU
- Применение паттернов проектирования (Facade, Singleton, Builder, Strategy, Command, Observer, Object Pool, Prototype, Mediator, State, Template Method, Adapter, Flyweight, Proxy)

## Зависимости

- **Vulkan SDK** — https://vulkan.lunarg.com/sdk/home
- **GLFW** — https://www.glfw.org/
- **GLM** — https://github.com/g-truc/glm
- **CMake** 3.20+

### Установка зависимостей

**Windows (vcpkg):**
```bash
vcpkg install glfw3:x64-windows glm:x64-windows
```

**Linux (Ubuntu/Debian):**
```bash
sudo apt-get install libglfw3-dev libglm-dev libvulkan-dev glslc
```

**macOS:**
```bash
brew install glfw glm
```

### Сборка

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . -j
```

### Запуск
```bash
./ParticleVulkan
```

### Управление

- Мышь — притягивает частицы к курсору
- = — добавить 100 частиц
- \- — удалить 100 частиц