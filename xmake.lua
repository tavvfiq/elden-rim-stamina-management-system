set_xmakever("2.8.2")

includes("D:/Modding/CommonLibSSE-NG")

set_project("ERSMS")
set_version("0.1.0")
set_license("GPL-3.0")

set_languages("c++23")
set_warnings("allextra")

add_requires("toml11")

add_rules("mode.debug", "mode.releasedbg")
set_defaultmode("releasedbg")

target("ersms")
	add_deps("commonlibsse-ng")
	add_packages("toml11")
	add_rules("commonlibsse-ng.plugin", {
		name = "ersms",
		author = "ERSMS",
		description = "Elden Ring style stamina (regen delay, block pause, bow/jump costs)",
		email = "unknown@example.com"
	})

	add_files("src/**.cpp")
	add_headerfiles("src/**.h")
	add_includedirs("src")
	set_pcxxheader("src/pch.h")
