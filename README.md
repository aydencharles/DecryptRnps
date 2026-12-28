# decrypt_rnps

PS5 payload that decrypts React Native PlayStation `.ps.bundle` files through `/dev/rnps`.

## Build

Requires the [PS5 Payload SDK](https://github.com/ps5-payload-dev/sdk).

```sh
export PS5_PAYLOAD_SDK=/path/to/ps5-payload-sdk
make
```

`make test` sends `decrypt_rnps.elf` to the console. `PS5_HOST` defaults to `ps5` and `PS5_PORT` defaults to `9021`.

## Usage

The payload takes no arguments. When it runs, it decrypts these bundles into `/data`:

- `/system_ex/rnps/apps/NPXS40002/application.ps.bundle` → `/data/NPXS40002.original.bin`
- `/system_ex/rnps/apps/NPXS40008/application.ps.bundle` → `/data/NPXS40008.original.bin`
- `/mnt/rnps/apps/NPXS40002/application.ps.bundle` → `/data/NPXS40002.ota.bin`
- `/mnt/rnps/apps/NPXS40008/application.ps.bundle` → `/data/NPXS40008.ota.bin`

## Credit

Based on [decrypt_rnps](https://github.com/zecoxao/decrypt_rnps) by [zecoxao](https://github.com/zecoxao), with contributions from [EchoStretch](https://github.com/EchoStretch).
