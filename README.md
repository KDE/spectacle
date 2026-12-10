# <img src="logo.png" width="48"/> Spectacle - The KDE Screenshot Utility

Spectacle is a screenshot taking utility for the KDE desktop. Spectacle
can also be used in non-KDE X11 desktop environments.

![Screenshot of Spectacle](https://cdn.kde.org/screenshots/spectacle/spectacle.png)

## Get help
You can get help in :
* Forum: https://discuss.kde.org/tag/spectacle
* Matrix: https://matrix.to/#/#kde:kde.org
* IRC: irc://irc.libera.chat/kde
## Contributing

Spectacle is developed under the KDE umbrella and uses KDE infrastructure
for development.

Please see the file [`CONTRIBUTING`](./CONTRIBUTING.md) for details on coding
style and how to contribute patches. Please note that pull requests on GitHub
aren't supported. The recommended way of contributing patches is via KDE's
instance of GitLab at https://invent.kde.org/plasma/spectacle.

When building Spectacle yourself (including when using kde-builder), you may
find that Spectacle is not authorized to take screenshots or recordings with
your system's installed KWin. To work around this, you can either also build
KWin from source, or use the `KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1`/\
`KWIN_WAYLAND_NO_PERMISSION_CHECKS=1` environment variables in your session.

If you want to use Spectacle to record itself, use the `--new-instance` option
to launch the instance of Spectacle you want to capture, and then use the usual
keyboard shortcuts to launch the instance that does the capturing.

## Release Schedule

Spectacle is released by KDE's release service and has three
major releases every year. They are numbered YY.MM, where YY is the two-
digit year and MM is the two-digit month. Major releases are made in April,
August and December every year. The Spectacle version follows the KDE
release service version.

## Reporting Bugs

Please report bugs at KDE's Bugzilla, available at https://bugs.kde.org/.

For discussions, the `#kde-devel` IRC channel and the kde-devel mailing list
are good places to post.
