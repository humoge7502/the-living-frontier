#!/usr/bin/env python3
"""Create the LivingFrontier.uproject + minimal UE module skeletons (Phase 1 prep).

Run from repo root: python Tools/build-tools/create_ue_modules.py
Deliberately minimal: valid Build.cs dependency graph (downward only, per .claude/rules/architecture.md)
and IMPLEMENT_MODULE stubs. Real gameplay code arrives in feature branches with tests.
Requires UE5 + VS to compile-verify — this script does NOT claim compilation.
"""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT / "Game"

# module -> extra public dependencies beyond Core/CoreUObject/Engine/InputCore
MODULES = {
    "LFCore": [],
    "LFGameplay": ["LFCore"],
    "LFCharacters": ["LFCore", "LFGameplay"],
    "LFWorld": ["LFCore"],
    "LFNetworking": ["LFCore", "OnlineSubsystem", "OnlineSubsystemUtils"],
    "LFEconomy": ["LFCore", "LFNetworking"],
    "LFAI": ["LFCore", "LFGameplay", "AIModule", "GameplayTasks"],
    "LFUI": ["LFCore", "UMG", "Slate", "SlateCore"],
}
BASE_DEPS = ["Core", "CoreUObject", "Engine", "InputCore"]


def write(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8", newline="\n")
    print(f"  {path.relative_to(ROOT)}")


def main() -> None:
    uproject = {
        "FileVersion": 3,
        "EngineAssociation": "5.7",
        "Category": "",
        "Description": "THE LIVING FRONTIER (working title) - persistent-world sci-fi exploration. Phase 1 vertical slice first (ADR-0003).",
        "Modules": [{"Name": m, "Type": "Runtime", "LoadingPhase": "Default"} for m in MODULES],
        "Plugins": [
            {"Name": "ModelingToolsEditorMode", "Enabled": True},
            {"Name": "EnhancedInput", "Enabled": True},
        ],
    }
    write(GAME / "LivingFrontier.uproject", json.dumps(uproject, indent=2) + "\n")

    for module, extra in MODULES.items():
        deps = BASE_DEPS[:1] + extra + BASE_DEPS[1:]  # Core first, then project deps, then rest
        deps_cs = ", ".join(f'"{d}"' for d in deps)
        write(GAME / "Source" / module / f"{module}.Build.cs", f"""using UnrealBuildTool;

public class {module} : ModuleRules
{{
    public {module}(ReadOnlyTargetRules Target) : base(Target)
    {{
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[] {{ {deps_cs} }});
        PrivateDependencyModuleNames.AddRange(new string[] {{ }});
    }}
}}
""")
        write(GAME / "Source" / module / "Public" / f"{module}.h", f"""#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

DECLARE_LOG_CATEGORY_EXTERN(Log{module}, Log, All);

/** {module} - see Documentation/TECHNICAL_DESIGN.md. Gameplay added per-feature with tests. */
class F{module}Module : public IModuleInterface
{{
public:
    virtual void StartupModule() override;
    virtual void ShutdownModule() override {{}}
}};
""")
        write(GAME / "Source" / module / "Private" / f"{module}.cpp", f"""#include "{module}.h"

DEFINE_LOG_CATEGORY(Log{module});

#define LOCTEXT_NAMESPACE "F{module}Module"

void F{module}Module::StartupModule()
{{
    UE_LOG(Log{module}, Log, TEXT("{module} started (Phase 1 skeleton)."));
}}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(F{module}Module, {module})
""")
    print(f"Done: {len(MODULES)} modules. EngineAssociation pinned to 5.7 - change to your installed UE version before first open if different (UE will offer conversion).")


if __name__ == "__main__":
    main()
