# Yambex 1.0.1 documentation

[Русский](README.md)

Start with the introduction, then follow the quick start for your role. Each quick start includes build
commands and expected results. Use the tables below to find a reference topic.

## First connection

| Chapter | What you will learn |
| --- | --- |
| [How the exchange works](en/00-overview.md) | Choose a role and relate a request address to an application field. |
| [First Slave reply](en/01-quick-start.md) | Build the desktop example, write a value and read it back. |
| [First Master request](en/01-master-quick-start.md) | Read 15 registers, then run a second exchange that returns an exception. |
| [UML diagrams of the exchange](UML_DIAGRAMS.en.md) | Trace request processing, buffer ownership and failure handling. |
| [Reading paths](USER_GUIDE_EN.md) | Move from your first exchange to firmware integration, or diagnose a failure. |

## Slave map and writes

| Chapter | What you will learn |
| --- | --- |
| [Map and addressing](en/03-register-model.md) | Place fields, arrays and ranges in the four Modbus address spaces. |
| [Data representation](en/04-data-types-and-callbacks.md) | Choose field widths, byte order, string representation and application types. |
| [Direct access and callbacks](CONTEXT_GUIDE_EN.md) | Choose bindings and contexts and handle partial writes. |
| [Access control and value validation](en/05-access-and-validation.md) | Set who can change a field and which values are valid. |
| [Write policies](en/write-policies.md) | Determine which values survive a failure and size the staging buffer. |
| [After a write](en/08-post-write-handlers.md) | Register post-write handlers and interpret success. |
| [Custom functions](en/11-custom-function-codes.md) | Define an application function and handle its result. |

## Polling devices with Master

| Chapter | What you will learn |
| --- | --- |
| [One operation](MASTER_GUIDE_EN.md) | Send a request and handle a reply, cancellation or timeout. |
| [Master configuration](en/master-configuration.md) | Select modules, types and descriptor storage. |
| [Fields in one reply](MASTER_FIELDS_EN.md) | Publish values and metadata under the selected lock. |
| [Request groups](en/master-groups.md) | Prepare a plan and choose when to publish the data. |
| [Line queue](en/master-executor.md) | Submit jobs to the executor and handle continuations. |
| [Periodic polling](en/master-poll.md) | Calculate the next start time. |
| [Device discovery](en/master-discovery.md) | Match device replies to discovery profiles. |

## Firmware integration

| Chapter | What you will learn |
| --- | --- |
| [Shared data and multiple ports](en/02-integration-model.md) | Determine context and buffer lifetimes and how long to hold a mutex. |
| [RTU transport](en/09-rtu-stream-check.md) | Assemble a frame and report serial-line events. |
| [TCP transport](en/tcp-integration.md) | Extract one frame from the stream and retain the remaining bytes. |
| [From desktop to board](en/07-platforms.md) | Select an adapter for your platform. |
| [Select protection for a request](en/technical/request-access.md) | Identify the area and range to select the required mutexes. |

## Reference and verification

| Chapter | What you will learn |
| --- | --- |
| [Functions and limits](SPECIFICATION.en.md) | Find the range, reply format and processing limits. |
| [Slave and common settings](en/06-configuration.md) | Find the prerequisites and effect of each setting. |
| [Slave API](en/slave-api.md) | Find a function declaration and its call requirements. |
| [Master API](en/master-api.md) | Check operation state, arguments, ownership and results. |
| [Exception codes](error_codes.en.md) | Identify the result seen by the client or transport. |
| [Table entries](registers/REGISTER_CAPABILITIES_EN.md) | Select a macro for the address space and access method. |
| [Static map](en/technical/static-map-profile.md) | Determine whether the compiler or application prepares the map. |
| [Field and rules in one row](en/technical/x-macro.md) | Define data and rules in one list. |
| [Example index](../examples/README.en.md) | Find a program by task and check its expected result. |
| [Exchange diagnostics](en/practice/09-testing-and-diagnostics.md) | Use the observed symptom to identify what to check. |
