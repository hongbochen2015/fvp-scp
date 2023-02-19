\ingroup GroupModules Modules
\defgroup GroupAtu Atu

# Module ATU Architecture

Copyright (c) 2023, Arm Limited. All rights reserved.

# Overview

The ATU provides means to convert the logical address (32 bit LA) from the MSCP
memory space to the physical address residing in the system memory.

This module implements the driver for configuring the Address Translation Unit.

# Module Design

This module provides an interface for other modules to configure address
translation regions with the output bus attributes during the runtime phase.

The module implementation varies depending on whether the cmake build flag
`SCP_ENABLE_ATU_INIT` is set in the Firmware.cmake file. This flag needs to be
set to true when the MSCP has permissions to configure the ATU registers. In
this case, the ATU driver module configures the ATU registers directly.

If the MSCP does not have permissions to configure the ATU registers, then the
security subsystem is assumed to be in control of the MSCP's ATU and the ATU
driver module binds to the transport module and relays the requests to the
security subsystem firmware.

The structure `atu_msg_buffer` is used to hold the most recently received
response from the security subsystem firmware. The header contains the command
id for which the response has been received. The payload contains the status
of the requested operation. Depending upon the requested operation the response
payload may contain additional data apart from the command status.

```C

/*!
 * \brief Buffer to hold the most recently received message
 */
struct atu_msg_buffer {
    /*! \brief Message header */
    uint32_t header;
    /*! \brief Message payload */
    uint32_t *payload;
    /*! \brief Size of the message payload */
    size_t payload_size;
};

```

# Usage

If the MSCP firmware has permission to configure the ATU then, the following
flag needs to be set in the Firmware cmake file.

```

set(SCP_ENABLE_ATU_INIT TRUE)

```

## ATU API Usage

The ATU API provides functions to set or remove translation regions in the
translation window. The API usage remains the same irrespective of whether the
MSCP configures the ATU or the security subsystem configures it.

The following example demonstrates how a module can utilize the ATU API:

- Bind to the `MOD_ATU_API_IDX_ATU` API during the bind stage.

```C

    static const struct mod_atu_api *atu_api;

    status = fwk_module_bind(
        FWK_ID_MODULE(FWK_MODULE_IDX_ATU),
        FWK_ID_API(FWK_MODULE_IDX_ATU, MOD_ATU_API_IDX_ATU),
        &atu_api);

```

- Use the API to set or remove translation regions.

```C

    /*
     * Variable to hold the region index returned by the the set_region()
     * function in the ATU interface after successful mapping.
     */
    uint8_t region_idx;

    /* Mapping of the translation region to be added */
    struct atu_mapping map = {
        /* Logical address start */
        .l_start = 0xA0000000,
        /* Logical address end */
        .l_end = 0xDFFFFFFF,
        /* Physical address start */
        .p_start = 0x100000000,
        /* Physical address end */
        .p_end = 0x13FFFFFFF,
    };

    /* Output bus attributes to be set for the translation region */
    uint8_t attributes_list[] =  {
        [0] = ATU_ENCODE_ATTR_VAL(MOD_ATU_ROBA_AXNSE, MOD_ATU_ROBA_SET_1),
        [1] = ATU_ENCODE_ATTR_VAL(MOD_ATU_ROBA_AXPROT1, MOD_ATU_ROBA_SET_0),
    };

    /* Map the address translation region */
    status = atu_api->set_region(&map, &region_idx, attributes_list,
        FWK_ARRAY_SIZE(attributes_list));

    if (status != FWK_SUCCESS) {
        return FWK_E_PANIC;
    }

    /* Do some work */

    /*
     * Optionally, remove the address translation region, when it's no longer
     * needed.
     */
    status = atu_api->remove_region(region_idx);

```

# Configuration Example

The following examples demonstrate how to populate the config data for the ATU
driver module.

## MSCP has permission to configure ATU

In this case, the MSCP controls the ATU and the ATU driver module config data
consists of the available address translation windows, the required translation
regions to be mapped and the output bus attributes to be set for a particular
translation region.

```config_atu.c```

```C

/* Provide details of the available address translation windows */
static const struct atu_tw_config regions[] = {
    [0] = {
        .base = SCP_ADDRESS_TRANSLATION_WINDOW0_BASE,
        .size = (1 * FWK_GIB),
    },
    [1] = {
        .base = SCP_ADDRESS_TRANSLATION_WINDOW1_BASE,
        .size = (1 * FWK_GIB),
    },
};

/*
 * Output bus attributes and the corresponding values to be set for the
 * translation region #0.
 */
uint8_t attributes[] = {
    ATU_ENCODE_ATTR_VAL(MOD_ATU_ROBA_AXNSE, MOD_ATU_ROBA_SET_1),
    ATU_ENCODE_ATTR_VAL(MOD_ATU_ROBA_AXPROT1, MOD_ATU_ROBA_SET_0),
};

/* Provide details of the address translation regions */
static const struct fwk_element translation_region_table[] = {
    [0] = {
        .name = "CMN_CONFIG_REGION",
        .data = &((
            struct mod_atu_region_config) {
            .log_addr = 0xA0000000,
            .phy_addr = 0x100000000,
            .size = (1 * FWK_GIB),
            .attributes_list = attributes,
            .attributes_count = 2,
        }),
    },
    [1] = {
        .name = "CLUSTER_UTILITY_AND_LCP_ACCESS",
        .data = &((
            struct mod_atu_region_config) {
            .log_addr = 0x60000000,
            .phy_addr = 0x200000000,
            .size = (256 * FWK_MIB),
        }),
    },
    [2] = {
        .name = "AP_SHARED_SRAM",
        .data = &((
            struct mod_atu_region_config) {
            .log_addr = 0x70000000,
            .phy_addr = 0x00000000,
            .size = (128 * FWK_MIB),
        }),
    },
    [3] = {
        .name = "AP_MMAP_PERIPHERALS",
        .data = &((
            struct mod_atu_region_config) {
            .log_addr = 0x90000000,
            .phy_addr = 0x20000000,
            .size = (256 * FWK_MIB),
        }),
    },
    [4] = {0},
};

static const struct fwk_element *atu_get_region_table(fwk_id_t module_id)
{
    return translation_region_table;
}

const struct fwk_module_config config_atu = {
    .data =
        &(struct mod_atu_config) {
            .atu_base = SCP_ATU_BASE_ADDR,
            .num_addr_trans_window = FWK_ARRAY_SIZE(regions),
            .tw_config = regions,
        },
    .elements = FWK_MODULE_DYNAMIC_ELEMENTS(atu_get_region_table),
};

```

## MSCP does not have permission to configure the ATU

In this case, the security subsystem has access to MSCP ATU and the firmware
relays the requests from modules to the security subsystem firmware during
runtime. The config data provides the details of the transport channel to
bind to. The ATU driver module will bind to this transport service to send the
ATU requests and receive responses. Region config data is not configured in
the module config data, instead the ATU API must be used to request for
configuring the translation region during the runtime phase.

```config_atu.c```

```C

/* Pass an empty table since the SCP firmware does not configure the ATU */
static const struct fwk_element translation_region_table[] = {0};

static const struct fwk_element *atu_get_region_table(fwk_id_t module_id)
{
    return translation_region_table;
}

const struct fwk_module_config config_atu = {
    .data =
        &(struct mod_atu_config) {
            .timer_id = FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_TIMER, 0),
            .transport_id =
                FWK_ID_ELEMENT_INIT(
                    FWK_MODULE_IDX_TRANSPORT,
                    SCP_PLATFORM_TRANSPORT_IDX_ATU),
        },
    .elements = FWK_MODULE_DYNAMIC_ELEMENTS(atu_get_region_table),
};

```

# Limitations

At the moment, the ATU driver does not support module id based ownership of the
mapped address translation regions.
