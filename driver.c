#include <ntddk.h>
#include <wdf.h>
#include <vhf.h>

// VID: 0x16C0, PID: 0x0804 (www.ynmgh.cn PlayerTeam) - 58 bytes
static UCHAR G_ReportDescriptor[] = {
    0x06, 0xA0, 0xFF, 0x09, 0xA2, 0xA1, 0x01,
    0x09, 0xA3, 0x09, 0xA4, 0x15, 0x81, 0x25, 0x7F, 0x35, 0x00, 0x45, 0xFF, 0x75, 0x08, 0x95, 0x40, 0xB1, 0x02,
    0x09, 0xA5, 0x15, 0x81, 0x25, 0x7F, 0x35, 0x00, 0x45, 0xFF, 0x75, 0x08, 0x95, 0x40, 0x81, 0x02,
    0x09, 0xA6, 0x15, 0x81, 0x25, 0x7F, 0x35, 0x00, 0x45, 0xFF, 0x75, 0x08, 0x95, 0x40, 0x91, 0x02,
    0xC0
};

typedef struct _DEVICE_CONTEXT {
    VHFHANDLE VhfHandle;
} DEVICE_CONTEXT, *PDEVICE_CONTEXT;

WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(DEVICE_CONTEXT, DeviceGetContext)

DRIVER_INITIALIZE DriverEntry;
EVT_WDF_DRIVER_DEVICE_ADD VirtualHidEvtDeviceAdd;
EVT_WDF_DEVICE_SELF_MANAGED_IO_CLEANUP VirtualHidEvtDeviceSelfManagedIoCleanup;
EVT_VHF_CLEANUP VirtualHidEvtVhfCleanup;

VOID
VirtualHidEvtVhfCleanup(
    _In_ PVOID VhfClientContext
)
{
    UNREFERENCED_PARAMETER(VhfClientContext);
}

VOID
VirtualHidEvtDeviceSelfManagedIoCleanup(
    _In_ WDFDEVICE Device
)
{
    PDEVICE_CONTEXT deviceContext = DeviceGetContext(Device);
    if (deviceContext->VhfHandle != NULL) {
        VHFHANDLE vhfHandle = deviceContext->VhfHandle;
        deviceContext->VhfHandle = NULL;
        VhfDelete(vhfHandle, TRUE);
    }
}

NTSTATUS
VirtualHidEvtDeviceAdd(
    _In_ WDFDRIVER Driver,
    _Inout_ PWDFDEVICE_INIT DeviceInit
)
{
    NTSTATUS status;
    WDF_PNPPOWER_EVENT_CALLBACKS pnpPowerCallbacks;
    WDF_OBJECT_ATTRIBUTES deviceAttributes;
    WDFDEVICE device;
    PDEVICE_CONTEXT deviceContext;
    VHF_CONFIG vhfConfig;

    UNREFERENCED_PARAMETER(Driver);

    WDF_PNPPOWER_EVENT_CALLBACKS_INIT(&pnpPowerCallbacks);
    pnpPowerCallbacks.EvtDeviceSelfManagedIoCleanup = VirtualHidEvtDeviceSelfManagedIoCleanup;
    WdfDeviceInitSetPnpPowerEventCallbacks(DeviceInit, &pnpPowerCallbacks);

    WDF_OBJECT_ATTRIBUTES_INIT_CONTEXT_TYPE(&deviceAttributes, DEVICE_CONTEXT);

    status = WdfDeviceCreate(&DeviceInit, &deviceAttributes, &device);
    if (!NT_SUCCESS(status)) {
        return status;
    }

    deviceContext = DeviceGetContext(device);
    deviceContext->VhfHandle = NULL;

    VHF_CONFIG_INIT(
        &vhfConfig,
        WdfDeviceWdmGetDeviceObject(device),
        (USHORT)sizeof(G_ReportDescriptor),
        G_ReportDescriptor
    );
    vhfConfig.VendorID = 0x16C0;
    vhfConfig.ProductID = 0x0804;
    vhfConfig.VersionNumber = 0x0100;
    vhfConfig.VhfClientContext = deviceContext;
    vhfConfig.EvtVhfCleanup = VirtualHidEvtVhfCleanup;

    status = VhfCreate(&vhfConfig, &deviceContext->VhfHandle);
    if (!NT_SUCCESS(status)) {
        return status;
    }

    status = VhfStart(deviceContext->VhfHandle);
    if (!NT_SUCCESS(status)) {
        VHFHANDLE vhfHandle = deviceContext->VhfHandle;
        deviceContext->VhfHandle = NULL;
        VhfDelete(vhfHandle, TRUE);
        return status;
    }

    return STATUS_SUCCESS;
}

NTSTATUS
DriverEntry(
    _In_ PDRIVER_OBJECT DriverObject,
    _In_ PUNICODE_STRING RegistryPath
)
{
    WDF_DRIVER_CONFIG config;

    WDF_DRIVER_CONFIG_INIT(&config, VirtualHidEvtDeviceAdd);
    return WdfDriverCreate(
        DriverObject,
        RegistryPath,
        WDF_NO_OBJECT_ATTRIBUTES,
        &config,
        WDF_NO_HANDLE
    );
}
