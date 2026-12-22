<?php

function cmd_COMPARE($redis){
	$redis->set("a", "aaa");
	$redis->set("b", "bbb");

	expect("EQUALS",	rawCommand($redis, "equals", "a", "a")				);
	expect("EQUALS",	rawCommand($redis, "equals", "a", "b") == false			);
	expect("MEQUALS",	rawCommand($redis, "mequals", "a", "a", "b") == [true, false]	);

	expect("COMPARE",	rawCommand($redis, "memcmp", "a", "a") == 0 			);
	expect("COMPARE",	rawCommand($redis, "memcmp", "a", "b") <  0 			);
	expect("COMPARE",	rawCommand($redis, "memcmp", "b", "a") >  0 			);

	expect("MCOMPARE",	rawCommand($redis, "mcompare", "a", "a", "b") == [0, -1]	);
	expect("MCOMPARE",	rawCommand($redis, "mcompare", "b", "a", "b") == [+1, 0]	);

	$redis->del(["a", "b"]);
}

