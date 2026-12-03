#pragma once

enum class InstallCommand
{
    Run,
    Quit,
    Install,
    Uninstall,
    Invalid
};

InstallCommand readInstallCommand();
int handleInstallCommand(InstallCommand command);
