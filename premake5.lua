project("lifgraphique")
    language "C++"
    kind "ConsoleApp"
    targetdir "../bin"
    targetname "lifgraphique"   -- nom du binaire
    links { "gkit" }
    includedirs { ".", "..", "../src/gKit" }
    files { "*.cpp",  "*.h"}
