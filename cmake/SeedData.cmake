# Сохраняем профили и пользовательские упражнения при повторной сборке.
if(NOT EXISTS "${dst}/exercises.txt")
    file(COPY "${src}/" DESTINATION "${dst}")
endif()
