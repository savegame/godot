def get_name():
    return "AuroraOS"


def can_build():
    # The engine is built with `platform=linuxbsd auroraos=yes`, this platform
    # only provides the AuroraOS exporter for the editor.
    return False


def get_opts():
    return []


def get_flags():
    return {}
