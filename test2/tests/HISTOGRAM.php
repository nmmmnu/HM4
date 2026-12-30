<?php

function cmd_HISTOGRAM($redis){
	$bounds = "1,2,3,4";

	$redis->del(["a", "b", "c", "d"]);

	// reserve & setall
	expect("HISTRESERVE",	rawCommand($redis, "histreserve",	$bounds, "a") == 1							);

	expect("HISTSETALL",	rawCommand($redis, "histsetall",	$bounds, "a", 5, 4, 3, 2, 1)						);
	expect("HISTCOUNTERS",	rawCommand($redis, "histcounters",	$bounds, "a") == [5, 4, 3, 2, 1]					);
	expect("HISTCOUNT",	rawCommand($redis, "histcount",	$bounds, "a") == 15								);

	// set
	expect("HISTSET",	rawCommand($redis, "histset",		$bounds, "a", 0, 10, 4, 0)						);
	expect("HISTCOUNTERS",	rawCommand($redis, "histcounters",	$bounds, "a") == [10, 4, 3, 2, 0]					);
	expect("HISTCOUNT",	rawCommand($redis, "histcount",	$bounds, "a") == 19								);

	// add & rem
	expect("HISTADD",	rawCommand($redis, "histadd",		$bounds, "a", 1, 1, 2, 3, 4, 5)						);
	expect("HISTCOUNTERS",	rawCommand($redis, "histcounters",	$bounds, "a") == [12, 5, 4, 3, 1]					);
	expect("HISTCOUNT",	rawCommand($redis, "histcount",		$bounds, "a") == 25							);

	expect("HISTREM",	rawCommand($redis, "histrem",		$bounds, "a", 1, 1, 1, 1, 1, 1)						);
	expect("HISTCOUNTERS",	rawCommand($redis, "histcounters",	$bounds, "a") == [6, 5, 4, 3, 1]					);
	expect("HISTCOUNT",	rawCommand($redis, "histcount",		$bounds, "a") == 19							);

	// percentiles
	expect("HISTPERCENTILE",	rawCommand($redis, "histpercentile", $bounds, "a", 0.50) == 2.0						);
	expect("HISTPERCENTILELINEAR",	abs(rawCommand($redis, "histpercentilelinear", $bounds, "a", 0.50) - 1.7) < 0.0001			);

	expect("HISTMPERCENTILE",	rawCommand($redis, "histmpercentile", $bounds, "a", 0.50, 0.90, 0.95) == [2, 4, 4]			);

	$mpl = rawCommand($redis, "histmpercentilelinear", $bounds, "a", 0.50, 0.90, 0.95);
	expect("HISTMPERCENTILELINEAR",	abs($mpl[0] - 1.7) < 0.0001 && abs($mpl[1] - 3.7) < 0.0001 && $mpl[2] == 4.0				);

	// merge & multi-key reads
	rawCommand($redis, "histsetall", $bounds, "b", 0, 1, 2, 3, 4);
	rawCommand($redis, "histsetall", $bounds, "c", 3, 2, 1, 0, 0);

	expect("HISTMERGE",	rawCommand($redis, "histmerge",		$bounds, "d", "a", "b", "c")						);
	expect("HISTCOUNTERS",	rawCommand($redis, "histcounters",	$bounds, "d") == [9, 8, 7, 6, 5]					);
	expect("HISTCOUNTERS",	rawCommand($redis, "histcounters",	$bounds, "a", "b", "c") == [9, 8, 7, 6, 5]				);
	expect("HISTCOUNT",	rawCommand($redis, "histcount",		$bounds, "a", "b", "c") == 35						);

	// similarity metrics
	rawCommand($redis, "histsetall",		$bounds, "a", 0, 1, 2, 3, 4);
	rawCommand($redis, "histsetall",		$bounds, "b", 0, 1, 2, 3, 6);
	rawCommand($redis, "histsetall",		$bounds, "c", 4, 3, 2, 1, 0);
	rawCommand($redis, "histsetall",		$bounds, "d", 1, 2, 3, 2, 1);

	expect("HISTOVERLAP",	abs(rawCommand($redis, "histoverlap",	$bounds, "a", "b") - 1.0) < 0.0001					);
	expect("HISTOVERLAP",	abs(rawCommand($redis, "histoverlap",	$bounds, "a", "c") - 0.4) < 0.0001					);

	$mo = rawCommand($redis, "histmoverlap",	$bounds, "a", "b", "c", "d");
	expect("HISTMOVERLAP",	abs($mo[0] - 1.0) < 0.0001 && abs($mo[1] - 0.4) < 0.0001 && abs($mo[2] - 0.6666667) < 0.0001);

	expect("HISTJACCARD",	abs(rawCommand($redis, "histjaccard",	$bounds, "a", "b") - 0.8333333) < 0.0001				);
	expect("HISTJACCARD",	abs(rawCommand($redis, "histjaccard",	$bounds, "a", "c") - 0.25) < 0.0001					);

	$mj = rawCommand($redis, "histmjaccard", $bounds, "a", "b", "c", "d");
	expect("HISTMJACCARD",	abs($mj[0] - 0.8333333) < 0.0001 && abs($mj[1] - 0.25) < 0.0001 && abs($mj[2] - 0.4615385) < 0.0001);

	expect("HISTCOSINE",	abs(rawCommand($redis, "histcosine", $bounds, "a", "b") - 0.9811558) < 0.0001					);
	expect("HISTCOSINE",	abs(rawCommand($redis, "histcosine", $bounds, "a", "c") - 0.3333333) < 0.0001					);

	$mc = rawCommand($redis, "histmcosine", $bounds, "a", "b", "c", "d");
	expect("HISTMCOSINE",	abs($mc[0] - 0.9811558) < 0.0001 && abs($mc[1] - 0.3333333) < 0.0001 && abs($mc[2] - 0.7539370) < 0.0001);

	$redis->del(["a", "b", "c", "d"]);
}

