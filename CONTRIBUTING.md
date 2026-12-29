# Contributing to Sim2027

Start with the [architecture guide](manuals/developer/Architecture.md) and the build instructions in README.md. Use a focused branch and separate mechanical moves from changes to simulation behavior.

1. Keep application UI in apps/ and reusable code in src/. Use local includes for siblings and repository-relative includes across components. Include dependencies explicitly. Avoid application headers inside shared components.
2. Put declarations in headers, separately compiled implementations in .cpp files and small inline or template definitions in .inl files. Add new compiled sources to their CMake target. Keep HLSL includes relative to the including shader.
3. Put tests in the corresponding tests/ area. Register CTest cases in cmake/Tests.cmake. Gate content tests on the assets they need. Run source checks and relevant content tests, and record the build configuration and results.
4. Run authoring scripts from the repository root. Check affected launch presets, manual links and asset generation paths when moving tools.
5. Keep runtime paths and saved settings compatible. Document format changes and provide a migration path. Keep public source changes separate from assets, credentials, local build products and proprietary inputs.
6. Preserve license notices. Describe any external dependencies, their origins and changes. Include reproduction steps and before/after measurements for performance work.
