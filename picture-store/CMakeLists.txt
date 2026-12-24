# septim_picture_store: the book of all pictures on the graphics card. Its header can be read by C++14.
add_library(septim_picture_store STATIC src/Store.cpp)
target_include_directories(septim_picture_store PUBLIC include)
set_target_properties(septim_picture_store PROPERTIES CXX_STANDARD 14)

if(PROJECT_IS_TOP_LEVEL)
    add_executable(store_replay tools/StoreReplay.cpp)
    target_link_libraries(store_replay PRIVATE septim_picture_store)
    target_include_directories(store_replay PRIVATE tests ../common/tests)
endif()

if(SEPTIM_PARTS_TESTS)
    find_package(Threads REQUIRED)
    add_executable(picture_store_tests tests/TestStore.cpp)
    target_link_libraries(picture_store_tests PRIVATE septim_picture_store septim_test Threads::Threads)
    add_test(NAME picture_store COMMAND picture_store_tests)
endif()
