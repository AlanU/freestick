# FreeStick for Flutter example

Lists the connected controllers and shows what FreeStick reports for each:
the controller API it is read through, its vendor and product IDs and where
they come from, its elements, mapping and rumble support, and the live state
of its buttons, axes and triggers.

```sh
flutter run -d macos     # or an iOS or Android device, windows, chrome
```

On Android the app's `MainActivity` forwards controller input to FreeStick.
In the browser, a controller appears after one of its buttons is pressed;
in Chrome and Edge, "Add controller (WebHID)" reads it in more detail.
