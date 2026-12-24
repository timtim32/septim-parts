# septim_pictures: says what is in a picture file, and where each of its levels is.
add_library(septim_pictures STATIC src/Dds.cpp src/Dxt.cpp src/Format.cpp src/Levels.cpp src/Others.cpp src/Picture.cpp
            src/Points.cpp src/Rows.cpp)
target_include_directories(septim_pictures PUBLIC include)

if(PROJECT_IS_TOP_LEVEL)
    add_executable(picture_info tools/PictureInfo.cpp)
    target_link_libraries(picture_info PRIVATE septim_pictures)
    add_executable(pictures_time tools/PicturesTime.cpp)
    target_link_libraries(pictures_time PRIVATE septim_pictures)
endif()

if(SEPTIM_PARTS_TESTS)
    add_executable(pictures_tests tests/TestDds.cpp tests/TestLevels.cpp tests/TestOthers.cpp tests/TestPoints.cpp)
    target_include_directories(pictures_tests PRIVATE src)
    target_link_libraries(pictures_tests PRIVATE septim_pictures septim_test)
    add_test(NAME pictures COMMAND pictures_tests)
endif()
