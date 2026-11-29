# Modules shared by all Apple platforms:
add_subdirectory(Utils)

# Modules of the particular Apple platform:
if(APPLE_MACOS)
    add_subdirectory(MacOS)
else() # iOS / tvOS
    add_subdirectory(iOS)
endif()
