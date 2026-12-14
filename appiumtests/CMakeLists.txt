# SPDX-License-Identifier: BSD-3-Clause
# SPDX-FileCopyrightText: 2022 Harald Sitter <sitter@kde.org>

if(NOT BUILD_TESTING OR NOT CMAKE_SYSTEM_NAME MATCHES "Linux")
    return()
endif()

# Error if CI can't find it
if(${KDECI_BUILD})
    find_package(SeleniumWebDriverATSPI REQUIRED)
else()
    find_package(SeleniumWebDriverATSPI)
endif()
set_package_properties(SeleniumWebDriverATSPI PROPERTIES
    DESCRIPTION "Server component for selenium tests using Linux accessibility infrastructure"
    PURPOSE "Needed for GUI tests"
    URL "https://invent.kde.org/sdk/selenium-webdriver-at-spi"
    TYPE OPTIONAL
)

if(NOT SeleniumWebDriverATSPI_FOUND)
    return()
endif()

add_test(
    NAME lastcapturemodetest
    COMMAND selenium-webdriver-at-spi-run ${CMAKE_CURRENT_SOURCE_DIR}/lastcapturemodetest.py
)
