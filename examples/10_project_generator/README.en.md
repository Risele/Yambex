# 10. Generated projects

[Русский](README.md)

From the package root

```sh
python examples/run.py 10-minimal 10-structured
```

Two saved projects are included. The runner builds the existing sources. It does not invoke the generator or the GUI.

| Project | Description | Sources | Manifest |
| --- | --- | --- | --- |
| `10-minimal` | C, direct register storage | [main.c](minimal/main.c) · [map](minimal/generated/generated_minimal_maps.c) | [JSON](minimal/project.json) |
| `10-structured` | C++, composite channel record | [main.cpp](structured/main.cpp) · [type](structured/native_types.h) · [map](structured/generated/generated_structured_maps.cpp) | [JSON](structured/project.json) |

Saved files under `generated` use output format 2. The manifests reference a schema in the full development tree. The generator and schema are unnecessary for these runs and are omitted. These runs do not establish that regeneration reproduces the saved files.

[All examples](../README.en.md)
