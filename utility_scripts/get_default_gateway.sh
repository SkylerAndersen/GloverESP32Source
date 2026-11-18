#!/bin/bash

netstat -rn | grep 'default' | grep -E '.+\..+\..+\..+' | awk '{print $2}'
