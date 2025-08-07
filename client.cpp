#include <winsock2.h>
#include <ws2tcpip.h>
#include <afxwin.h>
#include <stdio.h>
#include <iostream>
#include <string>
#include <nlohmann/json.hpp>
using json = nlohmann::json;

#define DEFAULT_PORT "27015"
#define USER_INPUT_PORT "23498"
#define DEFAULT_BUFLEN 512

UINT UserInputThread( LPVOID lpParam )
{
    int iResult;
    WSADATA wsaData;
    struct addrinfo *result = NULL,
                    *ptr = NULL,
                    hints;

    // Connect to listener socket in main thread
    ZeroMemory( &hints, sizeof(hints) );
    hints.ai_family   = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    iResult = WSAStartup(MAKEWORD(2,2), &wsaData);
    if (iResult != 0) {
        printf("WSAStartup failed: %d\n", iResult);
        return 1;
    }
    iResult = getaddrinfo("localhost", USER_INPUT_PORT, &hints, &result);
    if (iResult != 0) {
        printf("getaddrinfo failed: %d\n", iResult);
        WSACleanup();
        return 1;
    }

    // Attempt to connect to an address until one succeeds
    SOCKET ConnectSocket = INVALID_SOCKET;
    for(ptr=result; ptr != NULL ;ptr=ptr->ai_next) {

        // Create a SOCKET for connecting to server
        ConnectSocket = socket(ptr->ai_family, ptr->ai_socktype, 
            ptr->ai_protocol);
        if (ConnectSocket == INVALID_SOCKET) {
            printf("socket failed with error: %ld\n", WSAGetLastError());
            WSACleanup();
            return 1;
        }

        // Connect to server.
        iResult = connect( ConnectSocket, ptr->ai_addr, (int)ptr->ai_addrlen);
        if (iResult == SOCKET_ERROR) {
            closesocket(ConnectSocket);
            ConnectSocket = INVALID_SOCKET;
            continue;
        }
        break;
    }

    freeaddrinfo(result);

    if (ConnectSocket == INVALID_SOCKET) {
        printf("Unable to connect to server!\n");
        WSACleanup();
        return 1;
    }

    while (true)
    {
        std::string Message;
        std::getline(std::cin, Message);
        iResult = send(ConnectSocket, Message.c_str(), (int)Message.size() + 1, 0);
    }
}

// command: client <url> <username> <message>
int main(int argc, char** argv)
{
    if (argc != 3) {
        printf("Usage: client <server> <username>");
        return 0;
    }

    std::string Username = std::string(argv[2]);

    // Socket stuff
    int iResult;
    WSADATA wsaData;
    struct addrinfo *result = NULL,
                    *ptr = NULL,
                    hints;

    // Initialize Winsock
    iResult = WSAStartup(MAKEWORD(2,2), &wsaData);
    if (iResult != 0) {
        printf("WSAStartup failed: %d\n", iResult);
        return 1;
    }


    // Setup the listener socket for the user input thread
    ZeroMemory( &hints, sizeof(hints) );
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    hints.ai_flags = AI_PASSIVE;
    iResult = getaddrinfo("localhost", USER_INPUT_PORT, &hints, &result);
    if (iResult != 0) {
        printf("getaddrinfo failed: %d\n", iResult);
        WSACleanup();
        return 1;
    }
    SOCKET UserInputListenSocket = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
    if (UserInputListenSocket == INVALID_SOCKET) {
        printf("Error at socket(): %ld\n", WSAGetLastError());
        freeaddrinfo(result);
        WSACleanup();
        return 1;
    }
    iResult = bind( UserInputListenSocket, result->ai_addr, (int)result->ai_addrlen);
    if (iResult == SOCKET_ERROR) {
        printf("bind failed with error: %d\n", WSAGetLastError());
        freeaddrinfo(result);
        closesocket(UserInputListenSocket);
        WSACleanup();
        return 1;
    }
    freeaddrinfo(result);
    if ( listen( UserInputListenSocket, SOMAXCONN ) == SOCKET_ERROR ) {
        printf( "Listen failed with error: %ld\n", WSAGetLastError() );
        closesocket(UserInputListenSocket);
        WSACleanup();
        return 1;
    }
    // Startup user input thread and wait for the connection
    AfxBeginThread(UserInputThread, nullptr);
    SOCKET UserInputSocket = accept(UserInputListenSocket, nullptr, nullptr);
    if (UserInputSocket == INVALID_SOCKET) {
        printf("Error at socket(): %ld\n", WSAGetLastError());
        freeaddrinfo(result);
        WSACleanup();
        return 1;
    }
    printf("Connected to user input thread.\n");

    // We no longer need the listener socket
    closesocket(UserInputListenSocket);

    // Setup connect socket to the server
    ZeroMemory( &hints, sizeof(hints) );
    hints.ai_family   = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    // Resolve the server address and port
    iResult = getaddrinfo(argv[1], DEFAULT_PORT, &hints, &result);
    if (iResult != 0) {
        printf("getaddrinfo failed: %d\n", iResult);
        WSACleanup();
        return 1;
    }

    // Attempt to connect to an address until one succeeds
    SOCKET ConnectSocket = INVALID_SOCKET;
    for(ptr=result; ptr != NULL ;ptr=ptr->ai_next) {

        // Create a SOCKET for connecting to server
        ConnectSocket = socket(ptr->ai_family, ptr->ai_socktype, 
            ptr->ai_protocol);
        if (ConnectSocket == INVALID_SOCKET) {
            printf("socket failed with error: %ld\n", WSAGetLastError());
            WSACleanup();
            return 1;
        }

        // Connect to server.
        iResult = connect( ConnectSocket, ptr->ai_addr, (int)ptr->ai_addrlen);
        if (iResult == SOCKET_ERROR) {
            closesocket(ConnectSocket);
            ConnectSocket = INVALID_SOCKET;
            continue;
        }
        break;
    }

    freeaddrinfo(result);

    if (ConnectSocket == INVALID_SOCKET) {
        printf("Unable to connect to server!\n");
        WSACleanup();
        return 1;
    }

    // Send username to server
    send(ConnectSocket, Username.c_str(), (int)Username.size() + 1, 0);

    // Get the welcome payload from the server
    // Receive a new message
    const int JoinBufSize = 65536;
    char JoinBuf[JoinBufSize];
    ZeroMemory(JoinBuf, JoinBufSize);
    int JoinBytesIn = recv(ConnectSocket, JoinBuf, JoinBufSize, 0);
    std::string JoinPayload = std::string(JoinBuf);
    json JoinJson = json::parse(JoinPayload);
    // iterate the array
    for (json::iterator Entry = JoinJson.begin(); Entry != JoinJson.end(); ++Entry)
    {
        json EntryJson = *Entry;
        std::string MessageUser = EntryJson.at("username");
        std::string MessageMessage = EntryJson.at("message");
        std::cout << MessageUser << ": " << MessageMessage << std::endl;
    }

    // Create a set that checks between user input and server messages
    fd_set FDMaster;
    FD_ZERO(&FDMaster);
    FD_SET(UserInputSocket, &FDMaster);
    FD_SET(ConnectSocket, &FDMaster);

    while (true) 
    {
        fd_set FDCopy = FDMaster;

        int SocketCount = select(0, &FDCopy, nullptr, nullptr, nullptr);

        for (int SelectedSocketIdx = 0; SelectedSocketIdx < SocketCount; SelectedSocketIdx++)
        {
            SOCKET SelectedSocket = FDCopy.fd_array[SelectedSocketIdx];

            // Receive a new message
            const int BufSize = 4096;
            char Buf[BufSize];
            ZeroMemory(Buf, BufSize);
            int BytesIn = recv(SelectedSocket, Buf, BufSize, 0);
            std::string Message(Buf);

            if (SelectedSocket == UserInputSocket)
            {
                // Send data to the server if its from our user input socket

                json MessageJson = {
                    {"username", Username},
                    {"message", Message},
                };
                std::string MessagePayload = MessageJson.dump();
                send(ConnectSocket, MessagePayload.c_str(), (int)MessagePayload.size() + 1, 0);
            }
            else {
                // Otherwise we know the data is from the server and we can just output to the terminal
                json ReceiveJson = json::parse(Message);
                std::string MessageUser = ReceiveJson.at("username");
                std::string MessageMessage = ReceiveJson.at("message");
                std::cout << MessageUser << ": " << MessageMessage << std::endl;
            }
        }
    }

    // shutdown the connection for sending since no more data will be sent
    // the client can still use the ConnectSocket for receiving data
    iResult = shutdown(ConnectSocket, SD_SEND);
    if (iResult == SOCKET_ERROR) {
        printf("shutdown failed: %d\n", WSAGetLastError());
        closesocket(ConnectSocket);
        WSACleanup();
        return 1;
    }

    // shutdown the send half of the connection since no more data will be sent
    iResult = shutdown(UserInputSocket, SD_SEND);
    if (iResult == SOCKET_ERROR) {
        printf("shutdown failed: %d\n", WSAGetLastError());
        closesocket(UserInputSocket);
        WSACleanup();
        return 1;
    }

    // cleanup
    closesocket(ConnectSocket);
    closesocket(UserInputSocket);
    WSACleanup();

    return 0;
}
