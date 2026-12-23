cmake_minimum_required(VERSION 3.19)

project(KeyboardTrainer VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOUIC_SEARCH_PATHS src/ui)

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

set(SOURCES
    src/model/Enums.cpp
    src/model/Entity.cpp
    src/model/UserProfile.cpp
    src/model/SessionResult.cpp
    src/model/Exercise.cpp
    src/model/LessonExercise.cpp
    src/model/TextExercise.cpp
    src/layout/KeyboardLayout.cpp
    src/layout/Dictionary.cpp
    src/core/TypingMetricsEngine.cpp
    src/core/ExerciseSession.cpp
    src/containers/SessionFilter.cpp
    src/undo/UndoManager.cpp
    src/storage/FileStorage.cpp
    src/storage/ExerciseFactory.cpp
    src/controller/TrainerController.cpp
    src/ui/MainWindow.cpp
    src/ui/VirtualKeyboardWidget.cpp
    src/ui/TypingWidget.cpp
    src/ui/StatisticsDialog.cpp
    src/ui/ExerciseEditorDialog.cpp
)

set(HEADERS
    src/model/Enums.h
    src/model/Exceptions.h
    src/model/Entity.h
    src/model/UserProfile.h
    src/model/SessionResult.h
    src/model/Exercise.h
    src/model/LessonExercise.h
    src/model/TextExercise.h
    src/layout/KeyboardLayout.h
    src/layout/Dictionary.h
    src/core/ExerciseSession.h
    src/containers/List.h
    src/containers/Algorithms.h
    src/containers/Repository.h
    src/containers/SessionFilter.h
    src/undo/Command.h
    src/undo/UndoManager.h
    src/storage/RecordFormat.h
    src/storage/FileStorage.h
    src/storage/ExerciseFactory.h
    src/controller/TrainerController.h
    src/ui/MainWindow.h
    src/ui/VirtualKeyboardWidget.h
    src/ui/TypingWidget.h
    src/ui/StatisticsDialog.h
    src/ui/ExerciseEditorDialog.h
)

set(FORMS
    src/ui/MainWindow.ui
    src/ui/StatisticsDialog.ui
    src/ui/ExerciseEditorDialog.ui
)

add_library(TrainerModules STATIC ${SOURCES} ${HEADERS} ${FORMS})
target_include_directories(TrainerModules PUBLIC
    src/model src/layout src/core src/containers src/undo src/storage src/controller src/ui)
target_link_libraries(TrainerModules PUBLIC Qt6::Widgets)
if(MSVC)
    target_compile_options(TrainerModules PUBLIC /utf-8)
endif()

qt_add_executable(KeyboardTrainer WIN32 src/main.cpp)
target_link_libraries(KeyboardTrainer PRIVATE TrainerModules)
add_custom_command(TARGET KeyboardTrainer POST_BUILD
    COMMAND ${CMAKE_COMMAND} "-Dsrc=${CMAKE_CURRENT_SOURCE_DIR}/data"
            "-Ddst=$<TARGET_FILE_DIR:KeyboardTrainer>/data"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/SeedData.cmake" VERBATIM)

option(TRAINER_TESTS "Build Qt Test suites" OFF)
if(TRAINER_TESTS)
    enable_testing()
    find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
    foreach(target TrainerTests InterfaceTests)
        add_executable(${target} tests/${target}.cpp)
        target_link_libraries(${target} PRIVATE TrainerModules Qt6::Test)
        add_dependencies(${target} KeyboardTrainer)
        add_test(NAME ${target} COMMAND ${target})
        set_tests_properties(${target} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 90)
    endforeach()
endif()
