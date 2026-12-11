# Reading paths

[Русский](USER_GUIDE_RU.md)

## First Slave connection

Read the [introduction](en/00-overview.md) and run the [first exchange](en/01-quick-start.md). After
reading back 250, describe your [device map](en/03-register-model.md) and select the
[direct access or callbacks](CONTEXT_GUIDE_EN.md) and [write policy](en/write-policies.md). Then connect
your [shared data](en/02-integration-model.md) and the adapter for [RTU](en/09-rtu-stream-check.md) or
[TCP](en/tcp-integration.md).

## First Master connection

After the [introduction](en/00-overview.md), run the [FC03 request](en/01-master-quick-start.md). After
reading 15 registers, follow the [operation lifecycle](MASTER_GUIDE_EN.md) and select the
[device configuration](en/master-configuration.md). To transfer a reply into your application structure,
see [field publication](MASTER_FIELDS_EN.md) and
[example 13](../examples/13_master_fields/README.en.md).

## Diagnosing a rejected request

If a write on the second port returns `0x06`, look up the code in the
[exception table](error_codes.en.md). Use the [integration model](en/02-integration-model.md) to
identify the owner of the shared guard, then follow the checks for the
[observed symptom](en/practice/09-testing-and-diagnostics.md). For other questions, use the
[contents](README.en.md).
