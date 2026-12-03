# Mining pools and payout ownership

On first installation, the miner connects to `stratum+tcp://us.nexus-pool.com:3333` with worker `bc1qs0q0v2jphcaklxgnt9sg67p8vqerarvgm9eqah.defaultworker` and pool password `x`. This credits the maintainer. The same settings return after a factory reset. The public payout address authorizes no wallet spending.

To receive your own payouts, open **Pools** on the local dashboard. Enter your pool's address and port, the payout address or worker that pool expects, and the pool password. Save and watch for accepted shares. Check the worker on the pool's own dashboard as well.

In primary/failover mode, the miner normally uses the primary and switches when needed. In split mode, each enabled pool has a percentage and the total must equal 100. Each pool has its own connection, jobs and share submissions. The chip scheduler distributes work among available pools. An ordinary OTA upgrade preserves saved pool settings. [Factory pool configuration](product/k230/miner/avalon-home/nano3s/files/usrcon/pools.conf)
