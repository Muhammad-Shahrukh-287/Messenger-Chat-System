# 💬 Messenger Chat System

A desktop-based Messenger Chat System developed in **C++** using **Qt Framework**. The application enables users to communicate with each other over a Local Area Network (LAN) through a client-server architecture.

The project demonstrates the practical implementation of **Data Structures, Algorithms, Object-Oriented Programming (OOP), and Computer Networking** in a real-world messaging application.

## 🚀 Project Overview

The Messenger Chat System provides a graphical interface where users can connect, exchange messages, manage conversations, and perform different message operations.

The system follows a **Client-Server Architecture** in which the server manages client connections and routes messages between connected users using TCP sockets.

## ✨ Features

- **User Login:** Users can connect to the messaging system using their user accounts.
- **Real-Time Messaging:** Send and receive messages between connected computers.
- **Message Editing:** Modify previously sent messages.
- **Message Deletion:** Delete messages from conversations.
- **Undo Operations:** Restore previous actions using an undo mechanism.
- **Chat History:** Maintain and access previous conversations.
- **Message Search:** Search for specific messages.
- **Conversation Sorting:** Organize conversations according to the latest message timestamps.
- **LAN Communication:** Communicate between multiple computers connected to the same local network.
- **Graphical User Interface:** Interactive desktop interface developed using Qt Widgets.

## 🛠️ Technologies Used

| Technology | Purpose |
|---|---|
| C++ | Core programming language |
| Qt Widgets | Graphical User Interface |
| Qt Network | Network communication |
| TCP Sockets | Reliable client-server communication |
| OOP | Application structure and code organization |
| File Handling | Saving and loading chat data |

## 🧠 Data Structures & Algorithms

One of the main objectives of this project is to demonstrate the practical application of data structures and algorithms.

### Data Structures

| Data Structure | Application |
|---|---|
| Doubly Linked List | Managing chat messages and conversation history |
| Stack | Managing undo operations |
| Arrays | Storing and organizing conversation references |
| Structures / Classes | Organizing messages, users, and application data |

### Algorithms

| Algorithm | Application |
|---|---|
| Linear Search | Searching messages |
| Merge Sort | Sorting conversations by latest message timestamp |
| Stack Operations | Implementing undo functionality |

## 🏗️ System Architecture

The application follows a Client-Server Architecture.

1. **Server:** Accepts incoming client connections and manages message routing.
2. **Client:** Provides the graphical interface through which users communicate.
3. **TCP Communication:** Establishes reliable communication between the server and connected clients.
4. **Message Management:** Handles sending, receiving, editing, deleting, and storing messages.

### Communication Flow

```text
       CLIENT A                 CLIENT B
          |                        |
          |                        |
          +----------+-------------+
                     |
                TCP Sockets
                     |
               +-----------+
               |  SERVER   |
               +-----------+
                     |
              Message Routing
                     |
          +----------+----------+
          |                     |
       CLIENT A              CLIENT B
```

The server can run on one computer while clients connect from other computers on the same LAN.

## 📚 Object-Oriented Programming

The project incorporates important OOP concepts:

- **Classes and Objects:** Representing users, messages, and system components.
- **Encapsulation:** Managing data and operations within classes.
- **Inheritance:** Supporting reusable class structures.
- **Polymorphism:** Allowing flexible behavior through common interfaces.
- **Abstraction:** Separating implementation details from application functionality.

## 💻 Requirements

To build and run the project, you need:

- C++ Compiler
- Qt Framework
- Qt Creator (recommended IDE)
- Qt Widgets Module
- Qt Network Module
- Two or more computers connected to the same LAN for network testing.

## ⚙️ How to Run

1. Install Qt and Qt Creator.
2. Clone this repository:

```bash
git clone https://github.com/USERNAME/REPOSITORY-NAME.git
```

3. Open the project in Qt Creator.
4. Configure the project using the available build configuration.
5. Build and run the server application.
6. Run the client application.
7. Connect clients using the server's IP address and port.
8. Start communicating!

**Note:** The server must be running before clients can establish a connection. Configure the appropriate LAN IP address and port in the application.

## 🎯 Project Objectives

- Understand and implement fundamental data structures.
- Apply sorting and searching algorithms to practical problems.
- Develop a desktop application using C++ and Qt.
- Understand TCP socket programming and client-server communication.
- Apply OOP principles in a practical software development project.
- Build a functional messaging system with conversation management features.

## 👨‍💻 Development

**Project:** Messenger Chat System  
**Language:** C++  
**Framework:** Qt  
**Course:** Data Structures and Algorithms (DSA) Lab  
**Project Type:** Desktop Application / Networking

## 📌 Future Improvements

- User registration and account management.
- Secure message communication.
- Group chat functionality.
- File and image sharing.
- Online/offline user status.
- Improved message notifications.
## 📄 License

This project was developed for educational purposes as part of a Data Structures and Algorithms Lab project.
