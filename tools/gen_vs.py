#!/usr/bin/env python3
# Notepad++ plugins: Document Pane, Command Palette and Log Lexer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Writes the Visual Studio 2022 solution (NppPlugins.sln) and the plugin
# projects from the source folders, so that they never drift from CMake:
#
#   python tools/gen_vs.py
#
# Run it again after adding or removing source files.

import os
import uuid

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

PLATFORMS = ["x64", "Win32", "ARM64"]
CONFIGS = ["Debug", "Release"]

PROJECTS = [
    {
        "name": "DocumentPane",
        "guid": "{8C2F6E0B-5D1A-4E7B-9B2C-3F4A1D6E7C01}",
        "dirs": [("src/core", "core"), ("src/plugin", "plugin")],
        "shared": True,
        "static_dialog": True,
        "include": ["src", "src\\core", "src\\plugin"],
        "libs": "comctl32.lib;shlwapi.lib;shell32.lib;ole32.lib;oleaut32.lib;uxtheme.lib;comdlg32.lib;gdi32.lib;user32.lib;uuid.lib;msimg32.lib",
        "rc": "src/plugin/DocumentPane.rc",
    },
    {
        "name": "CommandPalette",
        "guid": "{3E9A51C2-7B44-4F0D-A8E1-6C2B9D0F4A12}",
        "dirs": [("src/core", "core"), ("src/plugin", "plugin")],
        "shared": True,
        "static_dialog": False,
        "include": ["src", "src\\plugin"],
        "libs": "comctl32.lib;shlwapi.lib;shell32.lib;ole32.lib;uxtheme.lib;comdlg32.lib;gdi32.lib;user32.lib",
        "rc": "src/plugin/CommandPalette.rc",
    },
    {
        "name": "LogLexer",
        "guid": "{6D3B8F14-2C5E-4A97-B1D8-7E0A4C9F5B23}",
        "dirs": [("src/core", "core"), ("src/plugin", "plugin")],
        "shared": True,
        "shared_sources": False,  # only the headers (Types.h, the Notepad++/Scintilla API)
        "static_dialog": False,
        "include": ["src", "src\\core", "src\\plugin"],
        "libs": "user32.lib;shell32.lib",
        "rc": "src/plugin/LogLexer.rc",
        "def": "src/plugin/LogLexer.def",
        "extra": [("config/LogLexer.xml", "Config")],
    },
]


def files_in(rel_dir, exts):
    full = os.path.join(ROOT, rel_dir)
    return sorted(f"{rel_dir}/{f}" for f in os.listdir(full) if os.path.splitext(f)[1] in exts)


def win(path):
    return path.replace("/", "\\")


def project_files(p):
    """(relative-to-project path, filter, kind) for every file."""
    base = p["name"]
    items = []
    for d, flt in p["dirs"]:
        for f in files_in(f"{base}/{d}", {".cpp"}):
            items.append((win(os.path.relpath(f, base)), flt, "ClCompile"))
        for f in files_in(f"{base}/{d}", {".h"}):
            items.append((win(os.path.relpath(f, base)), flt, "ClInclude"))
    if p["shared"]:
        if p.get("shared_sources", True):
            for f in files_in("Shared/common", {".cpp"}):
                items.append(("..\\" + win(f), "Shared", "ClCompile"))
        for f in files_in("Shared/common", {".h"}):
            items.append(("..\\" + win(f), "Shared", "ClInclude"))
        for f in files_in("Shared/npp", {".h"}):
            items.append(("..\\" + win(f), "Shared\\npp", "ClInclude"))
        if p["static_dialog"]:
            items.append(("..\\Shared\\npp\\StaticDialog.cpp", "Shared\\npp", "ClCompile"))
    items.append((win(p["rc"]), "Resources", "ResourceCompile"))
    if "def" in p:
        items.append((win(p["def"]), "Resources", "None"))
    for f, flt in p.get("extra", []):
        items.append((win(f), flt, "None"))
    return items


def vcxproj(p):
    inc = ";".join(f"$(ProjectDir){d}" for d in p["include"])
    inc += ";$(ProjectDir)..\\Shared\\common;$(ProjectDir)..\\Shared\\npp;%(AdditionalIncludeDirectories)"
    out = ['<?xml version="1.0" encoding="utf-8"?>',
           '<Project DefaultTargets="Build" xmlns="http://schemas.microsoft.com/developer/msbuild/2003">',
           '  <ItemGroup Label="ProjectConfigurations">']
    for c in CONFIGS:
        for pl in PLATFORMS:
            out += [f'    <ProjectConfiguration Include="{c}|{pl}">',
                    f'      <Configuration>{c}</Configuration>',
                    f'      <Platform>{pl}</Platform>',
                    '    </ProjectConfiguration>']
    out += ['  </ItemGroup>',
            '  <PropertyGroup Label="Globals">',
            '    <VCProjectVersion>17.0</VCProjectVersion>',
            f'    <ProjectGuid>{p["guid"]}</ProjectGuid>',
            f'    <RootNamespace>{p["name"]}</RootNamespace>',
            '    <WindowsTargetPlatformVersion>10.0</WindowsTargetPlatformVersion>',
            '  </PropertyGroup>',
            '  <Import Project="$(VCTargetsPath)\\Microsoft.Cpp.Default.props" />']
    for c in CONFIGS:
        for pl in PLATFORMS:
            out += [f'  <PropertyGroup Condition="\'$(Configuration)|$(Platform)\'==\'{c}|{pl}\'" Label="Configuration">',
                    '    <ConfigurationType>DynamicLibrary</ConfigurationType>',
                    f'    <UseDebugLibraries>{"true" if c == "Debug" else "false"}</UseDebugLibraries>',
                    '    <PlatformToolset>v143</PlatformToolset>']
            if c == "Release":
                out.append('    <WholeProgramOptimization>true</WholeProgramOptimization>')
            out += ['    <CharacterSet>Unicode</CharacterSet>', '  </PropertyGroup>']
    out += ['  <Import Project="$(VCTargetsPath)\\Microsoft.Cpp.props" />',
            '  <ImportGroup Label="PropertySheets">',
            '    <Import Project="$(UserRootDir)\\Microsoft.Cpp.$(Platform).user.props" Condition="exists(\'$(UserRootDir)\\Microsoft.Cpp.$(Platform).user.props\')" Label="LocalAppDataPlatform" />',
            '  </ImportGroup>',
            '  <PropertyGroup>',
            '    <OutDir>$(ProjectDir)..\\bin\\$(Platform)\\$(Configuration)\\$(ProjectName)\\</OutDir>',
            '    <IntDir>$(ProjectDir)..\\obj\\$(Platform)\\$(Configuration)\\$(ProjectName)\\</IntDir>',
            f'    <TargetName>{p["name"]}</TargetName>',
            '  </PropertyGroup>']
    for c in CONFIGS:
        for pl in PLATFORMS:
            debug = c == "Debug"
            defs = ("_DEBUG" if debug else "NDEBUG") + ";UNICODE;_UNICODE;NOMINMAX;WIN32_LEAN_AND_MEAN;_WINDOWS;_USRDLL;%(PreprocessorDefinitions)"
            out += [f'  <ItemDefinitionGroup Condition="\'$(Configuration)|$(Platform)\'==\'{c}|{pl}\'">',
                    '    <ClCompile>',
                    '      <WarningLevel>Level4</WarningLevel>',
                    '      <SDLCheck>true</SDLCheck>',
                    f'      <PreprocessorDefinitions>{defs}</PreprocessorDefinitions>',
                    '      <ConformanceMode>true</ConformanceMode>',
                    '      <LanguageStandard>stdcpp20</LanguageStandard>',
                    f'      <AdditionalIncludeDirectories>{inc}</AdditionalIncludeDirectories>',
                    '      <AdditionalOptions>/utf-8 /Zc:__cplusplus %(AdditionalOptions)</AdditionalOptions>',
                    f'      <RuntimeLibrary>{"MultiThreadedDebug" if debug else "MultiThreaded"}</RuntimeLibrary>']
            if not debug:
                out += ['      <FunctionLevelLinking>true</FunctionLevelLinking>',
                        '      <IntrinsicFunctions>true</IntrinsicFunctions>']
            out += ['    </ClCompile>',
                    '    <ResourceCompile>',
                    '      <AdditionalIncludeDirectories>$(ProjectDir)src\\plugin;%(AdditionalIncludeDirectories)</AdditionalIncludeDirectories>',
                    '    </ResourceCompile>',
                    '    <Link>',
                    '      <SubSystem>Windows</SubSystem>',
                    '      <GenerateDebugInformation>true</GenerateDebugInformation>',
                    '      <GenerateManifest>false</GenerateManifest>']
            if not debug:
                out += ['      <EnableCOMDATFolding>true</EnableCOMDATFolding>',
                        '      <OptimizeReferences>true</OptimizeReferences>']
            if "def" in p:
                out.append(f'      <ModuleDefinitionFile>$(ProjectDir){win(p["def"])}</ModuleDefinitionFile>')
            out += [f'      <AdditionalDependencies>{p["libs"]};%(AdditionalDependencies)</AdditionalDependencies>',
                    '    </Link>',
                    '  </ItemDefinitionGroup>']
    files = project_files(p)
    for kind in ("ClCompile", "ClInclude", "ResourceCompile", "None"):
        if not any(k == kind for _p, _f, k in files):
            continue
        out.append('  <ItemGroup>')
        for path, _flt, k in files:
            if k == kind:
                out.append(f'    <{kind} Include="{path}" />')
        out.append('  </ItemGroup>')
    out += ['  <Import Project="$(VCTargetsPath)\\Microsoft.Cpp.targets" />', '</Project>', '']
    return "\r\n".join(out)


def filters(p):
    files = project_files(p)
    names = sorted({flt for _p, flt, _k in files})
    out = ['<?xml version="1.0" encoding="utf-8"?>',
           '<Project ToolsVersion="4.0" xmlns="http://schemas.microsoft.com/developer/msbuild/2003">',
           '  <ItemGroup>']
    for n in names:
        guid = "{" + str(uuid.uuid5(uuid.NAMESPACE_URL, p["name"] + "/" + n)).upper() + "}"
        out += [f'    <Filter Include="{n}">', f'      <UniqueIdentifier>{guid}</UniqueIdentifier>', '    </Filter>']
    out.append('  </ItemGroup>')
    for kind in ("ClCompile", "ClInclude", "ResourceCompile", "None"):
        if not any(k == kind for _p, _f, k in files):
            continue
        out.append('  <ItemGroup>')
        for path, flt, k in files:
            if k == kind:
                out.append(f'    <{kind} Include="{path}"><Filter>{flt}</Filter></{kind}>')
        out.append('  </ItemGroup>')
    out += ['</Project>', '']
    return "\r\n".join(out)


def solution():
    sln_platform = {"x64": "x64", "Win32": "x86", "ARM64": "ARM64"}
    out = ['', 'Microsoft Visual Studio Solution File, Format Version 12.00', '# Visual Studio Version 17',
           'VisualStudioVersion = 17.0.31903.59', 'MinimumVisualStudioVersion = 10.0.40219.1']
    for p in PROJECTS:
        out += [f'Project("{{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}}") = "{p["name"]}", "{p["name"]}\\{p["name"]}.vcxproj", "{p["guid"]}"',
                'EndProject']
    out += ['Global', '\tGlobalSection(SolutionConfigurationPlatforms) = preSolution']
    for c in CONFIGS:
        for pl in PLATFORMS:
            out.append(f'\t\t{c}|{sln_platform[pl]} = {c}|{sln_platform[pl]}')
    out += ['\tEndGlobalSection', '\tGlobalSection(ProjectConfigurationPlatforms) = postSolution']
    for p in PROJECTS:
        for c in CONFIGS:
            for pl in PLATFORMS:
                s = f'{c}|{sln_platform[pl]}'
                out.append(f'\t\t{p["guid"]}.{s}.ActiveCfg = {c}|{pl}')
                out.append(f'\t\t{p["guid"]}.{s}.Build.0 = {c}|{pl}')
    out += ['\tEndGlobalSection', '\tGlobalSection(SolutionProperties) = preSolution', '\t\tHideSolutionNode = FALSE',
            '\tEndGlobalSection', '\tGlobalSection(ExtensibilityGlobals) = postSolution',
            '\t\tSolutionGuid = {4B1D2E3F-6A7B-4C8D-9E0F-1A2B3C4D5E6F}', '\tEndGlobalSection', 'EndGlobal', '']
    return "﻿" + "\r\n".join(out)


def write(rel, text):
    with open(os.path.join(ROOT, rel), "w", encoding="utf-8", newline="") as f:
        f.write(text)
    print("wrote", rel)


def main():
    for p in PROJECTS:
        write(f'{p["name"]}/{p["name"]}.vcxproj', vcxproj(p))
        write(f'{p["name"]}/{p["name"]}.vcxproj.filters', filters(p))
    write("NppPlugins.sln", solution())


if __name__ == "__main__":
    main()
