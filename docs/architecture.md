# Architecture {#design_architecture}

[TOC]

## Purpose

The FTP library transfers files between an application and an embedded
device over TCP, using a subset of FTP (RFC 959). It replaces sending raw
bytes over a socket with a defined protocol that includes integrity checks
and resumable transfers.

The library is linked into applications. It exposes two roles:

- **Client**: used by the application that sends (*deploys*) files to a
  device or fetches (*retrieves*) files from it.
- **Server**: runs on the device and stores or serves files in one root
  directory.

## Responsibilities

| The library is responsible for | The application is responsible for |
|---|---|
| Carrying out a deploy or retrieve request | Deciding what to deploy or retrieve, and when |
| Reporting the outcome of every request: success or failure, and why | Acting on that outcome |
| Detecting interruptions (connection lost, timeouts) and reporting them as resumable | Deciding whether and when to resume an interrupted transfer |
| Verifying every completed transfer with a CRC32 checksum | Choosing what to do if verification fails |
| Keeping every file inside the server's root directory | Choosing the root directory |
| Telling the device application which files arrived, once a session ends cleanly | Acting on those files |

## Components

The library follows a core and role architecture. Shared protocol code lives
in **core**; the **client** and **server** roles are built on top of it.
Dependencies point downwards only: core knows nothing about either role.

@image html Components.drawio.svg "Components and their dependencies"

| Component | Description |
|---|---|
| **core** | Shared protocol code: commands and replies, the control channel, file transfer and CRC32 |
| **client** | Makes deploy and retrieve requests for the application and reports each result |
| **server** | Answers requests on the device and notifies the device application when a session completes |

## How a request works

Requests are asynchronous: a call such as `deploy()` returns straight away
and the application carries on with other work. The transfer runs on the
client's worker thread, and the result is delivered through a callback.

@startuml "An asynchronous deploy request"
    ' Explicit colours so the diagram reads in light and dark mode
    skinparam backgroundColor                   transparent
    skinparam defaultFontColor                  #9E9E9E
    skinparam sequenceMessageAlign              center
    skinparam sequenceArrowColor                #9E9E9E
    skinparam sequenceLifeLineBorderColor       #9E9E9E
    skinparam sequenceLifeLineBackgroundColor   #534AB7
    skinparam sequenceParticipantBackgroundColor #534AB7
    skinparam sequenceParticipantBorderColor    #3C3489
    skinparam sequenceParticipantFontColor      #FFFFFF
    skinparam sequenceGroupBorderColor          #9E9E9E
    skinparam sequenceGroupHeaderFontColor      #9E9E9E
    skinparam noteBackgroundColor               #085041
    skinparam noteBorderColor                   #5DCAA5
    skinparam noteFontColor                     #E1F5EE
    hide footbox

    participant "Application"             as App
    participant "Client\n(worker thread)" as Client
    participant "Server"                  as Server

    App ->> Client : deploy(file, callback)
    note right of App : deploy() returns at once;\nthe application carries on

    group Transfer on the client's worker thread
        activate Client

        Client  ->  Server : FTP commands and file data
        Server  --> Client : replies

        Client  ->  Server : XCRC (checksum request)
        Server  --> Client : CRC32 of the server's copy

        Client ->> App : callback(result)
        deactivate Client
    end
@enduml

The result tells the application one of:

- **Succeeded**: the file arrived and its checksum matched.
- **Interrupted**: the connection was lost or timed out part-way. The
  transfer can be resumed; only the missing part is sent.
- **Failed**: the request cannot succeed as it stands, for example the file
  does not exist or the checksum did not match.

## Completion on the server

The device application must only use files that arrived complete and
verified. The server therefore notifies it once per session, when the client
ends the session cleanly with `QUIT`, listing the files deployed during that
session.

The rule that makes this safe:

- The client verifies every deploy by comparing its own CRC32 with the
  server's (`XCRC`).
- If they do not match, the client deletes the server's copy (`DELE`)
  before it quits.
- So when `QUIT` arrives, every file the server still holds from the
  session is complete and verified.

If the connection drops without `QUIT`, the session did not end cleanly and
the device application is not notified. Any partial file stays where it is,
so the client application can resume it later.

@startuml "Completing a deploy session"
    ' Explicit colours so the diagram reads in light and dark mode
    skinparam backgroundColor                    transparent
    skinparam defaultFontColor                   #9E9E9E
    skinparam sequenceMessageAlign               center
    skinparam sequenceArrowColor                 #9E9E9E
    skinparam sequenceLifeLineBorderColor        #9E9E9E
    skinparam sequenceLifeLineBackgroundColor    #534AB7
    skinparam sequenceParticipantBackgroundColor #534AB7
    skinparam sequenceParticipantBorderColor     #3C3489
    skinparam sequenceParticipantFontColor       #FFFFFF
    skinparam sequenceGroupBorderColor           #9E9E9E
    skinparam sequenceGroupHeaderFontColor       #9E9E9E
    hide footbox

    participant "Client"             as Client
    participant "Server"             as Server
    participant "Device\napplication" as Device

    Client  ->  Server : STOR file.bin, then file data
    Server  --> Client : 226 Transfer complete

    Client  ->  Server : XCRC file.bin
    Server  --> Client : CRC32 of the server's copy

    alt checksums match
        Client  ->  Server : QUIT
        Server  --> Client : 221 Goodbye
        Server  ->> Device : session complete: file.bin
    else checksums differ
        Client  ->  Server : DELE file.bin
        Server  --> Client : 250 Deleted
        Client  ->  Server : QUIT
        Server  --> Client : 221 Goodbye
        Server  ->> Device : session complete: no files
    end
@enduml

## Scope

- One client connects to one server.
- One client runs one request at a time. A request made while another is
  running is refused as busy.
- The server handles one client session at a time.
- Transfers use TCP only, in FTP's passive mode (the client opens the data
  connection).
- FTP commands used: `PASV`, `STOR`, `RETR`, `SIZE`, `REST`, `XCRC`, `DELE`,
  `QUIT`.
- No user authentication: the server only ever talks to this library's client.
