
threshold=50000
echo 16384 > /proc/sys/vm/min_free_kbytes

while :
do
	cat /proc/meminfo | \
	while read line;
	do 
		tmp=`echo $line|awk '{print $1}'`
		if [ "$tmp" = "MemFree:" ];then 
			free=`echo $line|awk '{print $2}'`
			echo free=$free
			if [ $free -lt $threshold ];then 
				echo "drop_cache"
				echo 3 > /proc/sys/vm/drop_caches
			fi
		fi
	done
	sleep 5
done
