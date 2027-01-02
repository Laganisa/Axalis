#include "frm/knet.h"
#include "manage/_nm.h"
#include "_macro.h"
#include "global/_io.h"
#include "tools/_asm.h"

static route_t route_table[8];

static int mask_bits(uint32_t mask)
{
    int cnt = 0;

    while (mask != 0)
    {
        mask &= mask - 1;
        cnt++;
    }

    return cnt;
}

int route_lookup(uint32_t dst_ip, uint32_t *next_hop)
{
    int32_t best = -1;
    int16_t best_bits = -1;

    for (int i = 0; i < ROUTE_MAX; i++)
    {

        int16_t bits = -1;

        if (!route_table[i].used)
        {
            continue;
        }
        if ((dst_ip & route_table[i].mask) != route_table[i].dest)
        {
            continue;
        }

        bits = mask_bits(route_table[i].mask);

        if (bits > best_bits)
        {
            best = i;
            best_bits = bits;
        }
    }

    if (best == -1)
    {
        return -1;
    }

    if (route_table[best].gateway == 0)
    {
        *next_hop = dst_ip;
    }
    else
    {
        *next_hop = route_table[best].gateway;
    }

    return 0;
}

int route_add(uint32_t dest, uint32_t mask, uint32_t gateway)
{
    uint32_t net = dest & mask;
    int empty = -1;

    for (int i = 0; i < ROUTE_MAX; i++)
    {
        if (!route_table[i].used)
        {
            if (empty == -1)
            {
                empty = i;
            }
            continue;
        }

        if (route_table[i].dest == net &&
            route_table[i].mask == mask)
        {
            return -1;
        }
    }

    if (empty == -1)
    {
        return -1;
    }

    route_table[empty].dest = net;
    route_table[empty].mask = mask;
    route_table[empty].gateway = gateway;
    route_table[empty].used = 1;

    return 0;
}

int route_del(uint32_t dest, uint32_t mask)
{
    uint32_t net = dest & mask;

    for (int i = 0; i < ROUTE_MAX; i++)
    {
        if (route_table[i].used &&
            route_table[i].dest == net &&
            route_table[i].mask == mask)
        {
            route_table[i].used = 0;
            return 0;
        }
    }

    return -1;
}

int route_get(uint32_t index, route_t *route)
{
    if (route == NULL || index >= ROUTE_MAX || !route_table[index].used)
    {
        return -1;
    }

    *route = route_table[index];
    return 0;
}
