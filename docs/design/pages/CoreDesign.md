# Core {#design_core}

[TOC]

## Overview

Shared protocol code for both roles: command and reply formats, the control
and data connections, checksums, and results. Namespace `FTP::Core`;
reference under @ref Core.

## Interaction

@image html CoreInteraction.drawio.svg "Core interaction"

## Classes and responsibilities

| Class | Responsibility |
|---|---|
| `Command` | One command; parsed from and formatted to a line |
| `Reply` / `ReplyParser` | One reply; built from one or more lines |
| `ControlChannel` | Sends and reads whole commands and replies |
| `DataConnection` | Sends or receives one file, in chunks |
| `fileSize()` / `fileCrc32()` | File size and CRC32, for resume and verification |
| `Result` / `ErrorCode` | Outcome of every runtime operation; interrupted or failed |
| `Timeouts` | Connect, reply and inactivity limits |

## Sequence diagrams

### Reading a reply that arrives in pieces

@startuml "Reading a reply that arrives in pieces"
    !include Theme.puml

    participant "Role"           as Role
    participant "ControlChannel" as Channel
    participant "ReplyParser"    as Parser
    participant "Remote peer"    as Peer

    Role -> Channel : readReply()
    activate Channel

        Peer    ->  Channel : "211-Features:\\r\\n SI"
        Channel ->  Parser  : feed("211-Features:")
        Peer    ->  Channel : "ZE\\r\\n211 End\\r\\n"
        Channel ->  Parser  : feed(" SIZE"), feed("211 End")
        Parser  --> Channel : Reply 211

    Channel --> Role : Reply 211
    deactivate Channel
@enduml

### Sending a file

@startuml "Sending a file"
    !include Theme.puml

    participant "Role"           as Role
    participant "DataConnection" as Data
    participant "Remote peer"    as Peer

    Role -> Data : sendFile(path, startOffset, onProgress)
    activate Data

        loop each 64 KiB chunk
            Data ->  Peer : chunk
            Data ->> Role : onProgress(bytesSoFar)
        end

        Data -> Peer : close (end of file)

    Data --> Role : success, or TimedOut if stalled
    deactivate Data
@enduml

## Acceptance tests

In `tests/core/`, failing until implemented:

- Formatting and parsing commands
- Formatting and parsing replies
- Exchanging commands and replies over a connection
- Reading from a connection that misbehaves
- Sending and receiving a file over a data connection
- Resuming a receive part-way through
- A data connection that stalls
- Checksums and file sizes
- Classifying failures
- Returning results
