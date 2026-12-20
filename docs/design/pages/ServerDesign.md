# Server {#design_server}

[TOC]

## Overview

Runs on the device: stores and serves files in one root directory, and
reports each completed session to the device application. Namespace
`FTP::Server`; reference under @ref Server.

## Interaction

@image html ServerInteraction.drawio.svg "Server interaction"

## Classes and responsibilities

| Class | Responsibility |
|---|---|
| `Server` | Accepts clients on a worker thread; reports completed sessions |
| `ServerSettings` | Address, port, root directory and timeouts |
| `SessionReport` | Client address and files deployed in a session |
| `Session` | Serves one client, from greeting to `QUIT` |
| `RootDirectory` | Keeps every file name inside the root directory |

## Commands

| Command | Action | Success | Failure |
|---|---|---|---|
| `PASV` | Open a data listener | `227` | `425` |
| `STOR name` | Receive a file | `150`, `226` | `425` `451` `501` |
| `RETR name` | Send a file | `150`, `226` | `425` `451` `501` `550` |
| `SIZE name` | Report file size | `213` | `501` `550` |
| `REST offset` | Start the next transfer at offset | `350` | `501` |
| `XCRC name` | Report file CRC32 | `250` | `501` `550` |
| `DELE name` | Delete a file | `250` | `501` `550` |
| `QUIT` | End the session | `221` | — |
| Other / invalid | — | — | `502` / `500` |

## Sequence diagrams

### Serving a deploy

@startuml "Serving a deploy"
    !include Theme.puml

    participant "Client"              as Client
    participant "Session"             as Session
    participant "RootDirectory"       as Root
    participant "Server"              as Server
    participant "Device\\napplication" as Device

    Server -> Session : run()
    activate Session

        Client  ->  Session : PASV
        Session --> Client  : 227
        Client  ->  Session : STOR file.bin
        Session ->  Root    : resolve("file.bin")
        Session --> Client  : 150
        Client  ->  Session : file data, then close
        Session --> Client  : 226
        Client  ->  Session : XCRC file.bin
        Session --> Client  : 250 CRC32
        Client  ->  Session : QUIT
        Session --> Client  : 221

    Session --> Server : SessionReport
    deactivate Session

    Server ->> Device : onSessionComplete(report)
@enduml

### A session that ends without QUIT

@startuml "A session that ends without QUIT"
    !include Theme.puml

    participant "Client"  as Client
    participant "Session" as Session
    participant "Server"  as Server

    Server -> Session : run()
    activate Session

        Client -x Session : connection lost

    Session --> Server : ConnectionClosed
    deactivate Session

    note over Server : no report; accepts the next client
@enduml

## Acceptance tests

In `tests/server/`, failing until implemented:

- Starting and stopping the server
- Reporting a completed session
- Storing and serving files
- Resuming transfers
- Checksums, sizes and deleting
- Handling commands that cannot be carried out
- Keeping files inside the root directory
