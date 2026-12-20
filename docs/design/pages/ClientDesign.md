# Client {#design_client}

[TOC]

## Overview

Used by the application to deploy files to, and retrieve files from, one
server. Requests return straight away; each result arrives through a
callback. Namespace `FTP::Client`; reference under @ref Client.

## Interaction

@image html ClientInteraction.drawio.svg "Client interaction"

## Classes and responsibilities

| Class | Responsibility |
|---|---|
| `Client` | Takes requests, runs them one at a time on its worker thread, calls back with the result |
| `ClientSettings` | Server address, port and timeouts |
| `TransferResult` | Outcome (`Succeeded`, `Interrupted`, `Failed`), error, bytes transferred |
| `Transfer` | Runs one request as a whole session: connect, transfer, verify, `QUIT` |
| `TransferRequest` | Direction, local file, remote name, and whether to resume |

## Commands

The commands `Transfer` sends for each request:

| Request | Commands |
|---|---|
| `deploy` | `PASV`, `STOR`, `XCRC`, `QUIT` |
| `resumeDeploy` | `SIZE`, `REST`, `PASV`, `STOR`, `XCRC`, `QUIT` |
| `retrieve` | `SIZE`, `PASV`, `RETR`, `XCRC`, `QUIT` |
| `resumeRetrieve` | `SIZE`, `REST`, `PASV`, `RETR`, `XCRC`, `QUIT` |

On a checksum mismatch, a deploy sends `DELE` before `QUIT`; a retrieve
deletes its local copy.

## Sequence diagrams

### Deploying a file

@startuml "Deploying a file"
    !include Theme.puml

    participant "Application" as App
    participant "Client"      as Client
    participant "Transfer"    as Transfer
    participant "Server"      as Server

    App ->> Client : deploy(file, onComplete)
    Client -> Transfer : run() on the worker thread
    activate Transfer

        Transfer ->  Server : connect
        Server   --> Transfer : 220
        Transfer ->  Server : PASV, STOR file.bin
        Transfer ->  Server : file data, then close
        Server   --> Transfer : 226
        Transfer ->  Server : XCRC file.bin
        Server   --> Transfer : 250 CRC32 (matches)
        Transfer ->  Server : QUIT

    Transfer --> Client : Succeeded
    deactivate Transfer

    Client ->> App : onComplete(Succeeded)
@enduml

### Resuming an interrupted deploy

@startuml "Resuming an interrupted deploy"
    !include Theme.puml

    participant "Application" as App
    participant "Client"      as Client
    participant "Server"      as Server

    App    ->> Client : deploy(file, onComplete)
    Client ->  Server : PASV, STOR, part of the data
    Client -x  Server : connection lost
    Client ->> App    : onComplete(Interrupted)

    App    ->> Client : resumeDeploy(file, onComplete)
    Client ->  Server : SIZE
    Server --> Client : 213 bytes already stored
    Client ->  Server : REST, PASV, STOR, the rest of the data
    Client ->  Server : XCRC, QUIT
    Client ->> App    : onComplete(Succeeded)
@enduml

## Acceptance tests

In `tests/client/`, failing until implemented:

- Making requests without blocking
- Deploying and retrieving files
- Resuming interrupted transfers
- Verifying transfers
