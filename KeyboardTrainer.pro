QT += widgets
CONFIG += c++17
TARGET = KeyboardTrainer
TEMPLATE = app

INCLUDEPATH += src/model src/layout src/core src/containers src/undo src/storage src/controller src/ui

SOURCES += \
    src/main.cpp \
    src/model/Enums.cpp \
    src/model/Entity.cpp \
    src/model/UserProfile.cpp \
    src/model/SessionResult.cpp \
    src/model/Exercise.cpp \
    src/model/LessonExercise.cpp \
    src/model/TextExercise.cpp \
    src/layout/KeyboardLayout.cpp \
    src/layout/Dictionary.cpp \
    src/core/TypingMetricsEngine.cpp \
    src/core/ExerciseSession.cpp \
    src/containers/SessionFilter.cpp \
    src/undo/UndoManager.cpp \
    src/storage/FileStorage.cpp \
    src/storage/ExerciseFactory.cpp \
    src/controller/TrainerController.cpp \
    src/ui/MainWindow.cpp \
    src/ui/VirtualKeyboardWidget.cpp \
    src/ui/TypingWidget.cpp \
    src/ui/StatisticsDialog.cpp \
    src/ui/ExerciseEditorDialog.cpp

HEADERS += \
    src/model/Enums.h \
    src/model/Exceptions.h \
    src/model/Entity.h \
    src/model/UserProfile.h \
    src/model/SessionResult.h \
    src/model/Exercise.h \
    src/model/LessonExercise.h \
    src/model/TextExercise.h \
    src/layout/KeyboardLayout.h \
    src/layout/Dictionary.h \
    src/core/ExerciseSession.h \
    src/containers/List.h \
    src/containers/Algorithms.h \
    src/containers/Repository.h \
    src/containers/SessionFilter.h \
    src/undo/Command.h \
    src/undo/UndoManager.h \
    src/storage/RecordFormat.h \
    src/storage/FileStorage.h \
    src/storage/ExerciseFactory.h \
    src/controller/TrainerController.h \
    src/ui/MainWindow.h \
    src/ui/VirtualKeyboardWidget.h \
    src/ui/TypingWidget.h \
    src/ui/StatisticsDialog.h \
    src/ui/ExerciseEditorDialog.h

FORMS += \
    src/ui/MainWindow.ui \
    src/ui/StatisticsDialog.ui \
    src/ui/ExerciseEditorDialog.ui
