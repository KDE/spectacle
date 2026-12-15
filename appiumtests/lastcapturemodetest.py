#!/usr/bin/env python3

# SPDX-FileCopyrightText: 2026 Noah Davis <noahadvs@gmail.com>
# SPDX-License-Identifier: MIT

import subprocess
import unittest
from typing import Final

from appium import webdriver
from appium.options.common.base import AppiumOptions
from appium.webdriver.common.appiumby import AppiumBy
from selenium.webdriver.common.action_chains import ActionChains
from selenium.webdriver.common.keys import Keys

APP_COMMAND: Final = "spectacle --new-instance --testmode"
CONFIG_FILE: Final = "~/.qttest/config/spectaclerc"


def read_config(group: str, key: str) -> subprocess.CompletedProcess:
    return subprocess.run(["kreadconfig6", "--file", CONFIG_FILE, "--group", group, "--key", key], check=True, capture_output=True)


def write_config(group: str, key: str, value: str) -> subprocess.CompletedProcess:
    return subprocess.run(["kwriteconfig6", "--file", CONFIG_FILE, "--group", group, "--key", key, value], check=True, capture_output=True)


def get_driver(app_command: str = APP_COMMAND) -> webdriver.Remote:
    options = AppiumOptions()
    options.set_capability("app", app_command)
    driver = webdriver.Remote(command_executor='http://127.0.0.1:4723', options=options)
    driver.implicitly_wait = 5
    return driver


class LastCaptureModeTest(unittest.TestCase):
    # def setUpClass(self) -> None:
    # def setUp(self) -> None:
    # def tearDown(self) -> None:
    # def tearDownClass(self) -> None:


    def test_set_capture_mode(self) -> None:
        driver = get_driver(app_command=f"{APP_COMMAND} --launchonly")
        self.assertEqual(len(driver.find_elements(by=AppiumBy.ACCESSIBILITY_ID, value="dialog_page_root")), 1)
        # Open settings dialog
        driver.find_element(by=AppiumBy.ACCESSIBILITY_ID, value="configure_button").click()
        # Find combobox
        driver.find_element(by=AppiumBy.ACCESSIBILITY_ID, value="kcfg_launchAction").click()
        # Select combobox setting
        ActionChains(driver).key_down(Keys.DOWN).key_up(Keys.DOWN).key_down(Keys.DOWN).key_up(Keys.DOWN).key_down(Keys.RETURN).key_up(Keys.RETURN).perform()
        # Close settings dialog
        ActionChains(driver).key_down(Keys.RETURN).key_up(Keys.RETURN).perform()
        # Start rectangle capture
        driver.find_element(by=AppiumBy.ACCESSIBILITY_ID, value="rectangular_region_button").click()
        self.assertEqual(len(driver.find_elements(by=AppiumBy.ACCESSIBILITY_ID, value="capture_overlay_root")), 1)
        # Accept
        ActionChains(driver).key_down(Keys.RETURN).key_up(Keys.RETURN).perform()
        # Quit to save the settings to the settings file
        self.assertEqual(len(driver.find_elements(by=AppiumBy.ACCESSIBILITY_ID, value="viewer_page_root")), 1)
        ActionChains(driver).key_down(Keys.ESCAPE).key_up(Keys.ESCAPE).perform()
        driver.quit()


    def test_use_capture_mode(self) -> None:
        driver = get_driver()
        self.assertEqual(len(driver.find_elements(by=AppiumBy.ACCESSIBILITY_ID, value="capture_overlay_root")), 1)
        driver.quit()


    def test_set_capture_mode_2(self) -> None:
        driver = get_driver(app_command=f"{APP_COMMAND} --launchonly")
        self.assertEqual(len(driver.find_elements(by=AppiumBy.ACCESSIBILITY_ID, value="dialog_page_root")), 1)
        driver.find_element(by=AppiumBy.ACCESSIBILITY_ID, value="all_screens_button").click()
        self.assertEqual(len(driver.find_elements(by=AppiumBy.ACCESSIBILITY_ID, value="viewer_page_root")), 1)
        ActionChains(driver).key_down(Keys.ESCAPE).key_up(Keys.ESCAPE).perform()
        driver.quit()


    def test_use_capture_mode_2(self) -> None:
        driver = get_driver()
        self.assertEqual(len(driver.find_elements(by=AppiumBy.ACCESSIBILITY_ID, value="viewer_page_root")), 1)
        driver.quit()


if __name__ == '__main__':
    unittest.main()
