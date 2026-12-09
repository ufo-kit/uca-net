## uca-net

A transparent TCP-based network bridge camera for remote access of libuca
cameras.

### Installation and usage

The only dependency is libuca itself and any camera you wish to access. Build
the server and client with

    $ mkdir build && cd build
    $ cmake ..
    $ make && (sudo) make install

Now, you can start a server on a remote machine with

    $ ucad mock

and connect to it from any other machine, e.g.

    $ uca-grab -p host=foo.bar.com:4567 -n 10 net            # grab ten frames
    $ uca-camera-control -c net     # control graphically

or from [Concert](https://github.com/ufo-kit/concert)

```python
from concert.devices.cameras.uca import Camera

camera = Camera('net', {'host': 'foo.bar:1234'})

with camera.recording():
    print(camera.grab())
```

Besides using the `host` property one can also set the `UCA_NET_HOST`
environment variable to set the host and port of the remote `ucad` service.

### Reading long property values

Build both `ucad` on the camera host and the `net` plugin on the client from
this branch to read text properties up to 16 MiB including the terminating
NUL. The client requests a length-prefixed reply over TCP. Image streaming
uses ZeroMQ independently. Install the libzmq and JSON-GLib development
packages before building to enable streaming.

Leave `UCA_NET_LEGACY_PROPERTIES` unset for an updated pair. When upgrading
one side at a time, set it in the environment of the process indicated below.
The two older implementations use the same request ID for different formats.

| Older peer | Setting on the updated side |
|---|---|
| Upstream client with a 128-byte reply field | The updated daemon serves this format by default. |
| Client from the original `large-property-request` branch | Start the updated daemon with `UCA_NET_LEGACY_PROPERTIES=native`. |
| Upstream daemon with a 128-byte reply field | Start the updated client with `UCA_NET_LEGACY_PROPERTIES=fixed`. |
| Daemon from the original `large-property-request` branch | Start the updated client with `UCA_NET_LEGACY_PROPERTIES=native`. |

An updated daemon accepts the new request in every mode. Property writes
and property descriptions still use their existing fixed-size fields.
