cmake_minimum_required(VERSION 3.21)
project(MessengerChatSystem VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Network Widgets Test)

# ---- core: pure C++ (no Qt) - data structures, model, file handling ----
add_library(mcs_core STATIC
    src/core/DoublyLinkedList.h
    src/core/Stack.h
    src/core/DynamicArray.h
    src/core/Message.h        src/core/Message.cpp
    src/core/User.h
    src/core/Conversation.h   src/core/Conversation.cpp
    src/core/ChatStore.h      src/core/ChatStore.cpp
    src/core/UndoAction.h
    src/core/FileHandler.h    src/core/FileHandler.cpp
    src/core/Reports.h        src/core/Reports.cpp
)
target_include_directories(mcs_core PUBLIC src)

# ---- networking: protocol, server, client socket ----
add_library(mcs_net STATIC
    src/net/Protocol.h        src/net/Protocol.cpp
    src/net/ChatServer.h      src/net/ChatServer.cpp
    src/net/NetworkHandler.h  src/net/NetworkHandler.cpp
)
target_link_libraries(mcs_net PUBLIC mcs_core Qt6::Core Qt6::Network)

# ---- desktop client (GUI) ----
add_executable(MessengerChatSystem WIN32
    src/main.cpp
    src/app/MessengerApp.h    src/app/MessengerApp.cpp
    src/gui/Theme.h
    src/gui/ChatDelegates.h   src/gui/ChatDelegates.cpp
    src/gui/LoginDialog.h     src/gui/LoginDialog.cpp
    src/gui/MainWindow.h      src/gui/MainWindow.cpp
    src/gui/InspectorPanel.h  src/gui/InspectorPanel.cpp
    src/gui/ReportsDialog.h   src/gui/ReportsDialog.cpp
)
target_link_libraries(MessengerChatSystem PRIVATE mcs_net Qt6::Widgets)

# ---- optional headless server ----
add_executable(messenger_server src/server_main.cpp)
target_link_libraries(messenger_server PRIVATE mcs_net)

# ---- tests ----
enable_testing()
add_executable(test_core tests/test_core.cpp)
target_link_libraries(test_core PRIVATE mcs_core)
add_test(NAME core COMMAND test_core)

add_executable(test_network tests/test_network.cpp src/app/MessengerApp.cpp)
target_link_libraries(test_network PRIVATE mcs_net Qt6::Test)
add_test(NAME network COMMAND test_network)

if(MINGW)
    target_link_options(MessengerChatSystem PRIVATE -static-libgcc -static-libstdc++)
endif()
