// SPDX-License-Identifier: GPL-2.0
/*
 * Input boost: raise cpufreq policy minimums briefly on touch/key
 * input so interaction starts at a responsive frequency instead of
 * waiting for schedutil to ramp. Adapted from the concept of
 * Sultan Alsawaf's cpu_input_boost in the E404 4.19 kernel.
 */
#define pr_fmt(fmt) "input_boost: " fmt

#include <linux/cpufreq.h>
#include <linux/input.h>
#include <linux/moduleparam.h>
#include <linux/slab.h>
#include <linux/workqueue.h>

static unsigned int boost_ms __read_mostly = 100;
module_param(boost_ms, uint, 0644);

/* Boost floor as a percentage of each policy's maximum frequency. */
static unsigned int boost_pct __read_mostly = 60;
module_param(boost_pct, uint, 0644);

static atomic_long_t boost_expires;
static struct delayed_work unboost_work;

static void apply_boost(bool boost)
{
	unsigned int cpu;

	for_each_possible_cpu(cpu) {
		struct cpufreq_policy *policy = cpufreq_cpu_get(cpu);

		if (!policy)
			continue;
		if (policy->cpu == cpu) {
			unsigned int floor = boost ?
				policy->cpuinfo.max_freq * boost_pct / 100 :
				policy->cpuinfo.min_freq;

			if (policy->min != floor) {
				policy->min = floor;
				cpufreq_update_policy(cpu);
			}
		}
		cpufreq_cpu_put(policy);
	}
}

static void unboost_worker(struct work_struct *work)
{
	if (time_before(jiffies, (unsigned long)atomic_long_read(&boost_expires))) {
		schedule_delayed_work(&unboost_work,
				      (unsigned long)atomic_long_read(&boost_expires) - jiffies);
		return;
	}
	apply_boost(false);
}

static void input_boost_event(struct input_handle *handle,
			      unsigned int type, unsigned int code, int value)
{
	if (type != EV_KEY && type != EV_ABS)
		return;

	atomic_long_set(&boost_expires,
			jiffies + msecs_to_jiffies(boost_ms));
	apply_boost(true);
	schedule_delayed_work(&unboost_work, msecs_to_jiffies(boost_ms));
}

static int input_boost_connect(struct input_handler *handler,
			       struct input_dev *dev,
			       const struct input_device_id *id)
{
	struct input_handle *handle;
	int ret;

	handle = kzalloc(sizeof(*handle), GFP_KERNEL);
	if (!handle)
		return -ENOMEM;

	handle->dev = dev;
	handle->handler = handler;
	handle->name = "input_boost";

	ret = input_register_handle(handle);
	if (ret)
		goto err_free;

	ret = input_open_device(handle);
	if (ret)
		goto err_unregister;

	return 0;

err_unregister:
	input_unregister_handle(handle);
err_free:
	kfree(handle);
	return ret;
}

static void input_boost_disconnect(struct input_handle *handle)
{
	input_close_device(handle);
	input_unregister_handle(handle);
	kfree(handle);
}

static const struct input_device_id input_boost_ids[] = {
	{ .driver_info = 1 },
	{ }
};

static struct input_handler input_boost_handler = {
	.event		= input_boost_event,
	.connect	= input_boost_connect,
	.disconnect	= input_boost_disconnect,
	.name		= "input_boost",
	.id_table	= input_boost_ids,
};

static int __init input_boost_init(void)
{
	INIT_DELAYED_WORK(&unboost_work, unboost_worker);
	return input_register_handler(&input_boost_handler);
}
late_initcall(input_boost_init);
