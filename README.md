# ZeroVita

ZeroTier for PS Vita. Join a network from LiveArea and leave the connection running in a background service while you use other apps.

## Install

1. Download [ZeroVita.vpk](../../releases/latest/download/ZeroVita.vpk) and install it with VitaShell on a modded PS Vita.
2. Open **ZeroVita**, choose **Edit network**, and enter your 16-character ZeroTier network ID. Press **START** to save, then **Cross** to queue the connection and return to LiveArea. Open ZeroVita again to start the service. Once it starts, reopen the app to see the connection status and node ID.
3. For a private network, open [ZeroTier Central](https://my.zerotier.com/) and authorize the member whose node ID matches the one shown in ZeroVita. Assign it a managed IPv4 address if your network doesn't assign one automatically.
4. Once ZeroVita shows **Connected**, press **START** or the **PS button** to return to LiveArea. To end the session, reopen ZeroVita and choose **Disconnect**.

After a reboot, opening ZeroVita starts the saved network again unless you previously chose Disconnect. ZeroVita uses a user-mode background application and needs no taiHEN plugin. The Vita must stay powered on, and manually putting it to sleep pauses networking. The app uses libzt's userspace networking stack. To reach a separately installed VitaAgentBridge, connect your client to the Vita's ZeroTier IPv4 address on TCP port **1348** with your existing Bridge token.

The network setting and generated node identity are stored on the Vita in `ux0:data/zerovita/`. Keep `identity.secret` private and retain it if you want the Vita to keep the same node ID after reinstalling.

## Build

Install [VitaSDK](https://vitasdk.org/), Git, CMake and Python 3. With `VITASDK` set, run:

```sh
./build.sh
```

The script checks out the pinned libzt sources, applies the Vita portability patches, and produces `build/ZeroVita.vpk`.

## Credits

Uses [libzt](https://github.com/zerotier/libzt) and [ZeroTier One](https://github.com/zerotier/ZeroTierOne), with the background application layout documented by [BGFTP](https://github.com/GrapheneCt/BGFTP) and the shared display approach demonstrated in [SharedFb-PSV](https://github.com/GrapheneCt/SharedFb-PSV). The bitmap font is from [font8x8](https://github.com/dhepper/font8x8).

ZeroVita's own source and artwork are covered by [LICENSE](LICENSE). See [upstream terms](licenses/ZeroTier.txt) and [dependency notices](licenses/ZeroTier-ThirdParty.txt) for the bundled ZeroTier components.
