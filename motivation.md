## Motivation: Detailed Analysis

### 1-Conf Variance

Variance is baked into PoW, but cutting the target to 1 minute scales the extremes proportionally: every 7th transaction waiting over 20 minutes becomes every 7th over 2 minutes.
This keeps even the rarest outliers tolerable.

**Table: Probabilities of a 1-conf Transaction Confirming Before Given Time**
<p align="center"><img src="img/1conf-wait-p_by_time.png"></img></p>

### Multi-conf Variance

Variance affects multi-confirmation cases, too, albeit to a lesser extent:

- A 6-conf target of 60 minutes stretches past 80 minutes about 1 in 5 times, slowing high-value transfers.
- Progress stalls due to 1-conf variance, leaving users guessing; this is especially problematic with services that do not recognize transfers as pending until the first confirmation arrives (e.g. Trust Wallet and Binance).

A 1-minute target fixes this as well: a 60-conf wait aligns closer to 60 minutes, with just a 0.86% chance of exceeding 80 minutes, making multi-conf more reliable and predictable.

**Table: Probabilities of a Multi-conf Target Transaction Wait Time Completing Before Given Time (Target Wait = 60 minutes)**
<p align="center"><img src="img/Nconf-wait-p_by_time.png"></img></p>

Likewise, we can analyze a 10-minute target wait (i.e., the familiar 1-conf case discussed earlier):

**Table: Probabilities of a Multi-conf Target Transaction Wait Time Completing Before Given Time (Target Wait = 10 minutes)**
<p align="center"><img src="img/Nconf-wait-p_by_time_10.png"></img></p>

We can observe that a 10-minute 1-conf has about a 1 in 7 chance of exceeding 20 minutes, while a 1-minute 10-conf has only about a 1 in 200 chance of exceeding 20 minutes.

### Perceived Blockchain Slowness

Beyond actual waits, the blockchain's pace feels slow because longer intervals dominate the timeline.
When a user opens a block explorer, there is a 50% chance the current interval exceeds 17 minutes ([Erlang distribution](https://en.wikipedia.org/wiki/Erlang_distribution)), a phenomenon known as [the hitchhiker's paradox](https://r6.ca/blog/20180225T160548Z.html).
The figure below illustrates this.

**Figure 1: Example Random Durations with 10-Minute Average**
<p align="center"><img src="img/fig1.png"></img></p>

In this example, the average is 10 minutes (70 minutes total over 7 block intervals), with five short intervals, yet 46 of the 70 minutes belong to longer ones.
Users starting transactions are more likely to hit the longer ones, spawning sayings like "A watched block never confirms."

A 1-minute target softens this: when opening a block explorer, 50% of current intervals exceed 1.7 minutes, still feeling short to most.

### Block Interval Game

To better illustrate just how much variance there is, we have created a game ([play](https://fablous-18ff29.gitlab.io/?d=2025-12-09), [source](https://gitlab.com/0353F40E/fablous/-/blob/master/extras/game/index.html)) that loads 24 hours of real Bitcoin Cash block intervals and lets players pick a random point on the timeline to simulate making a transaction.

**Figure: Block Interval Game**
<p align="center"><img src="img/game1.png" width="50%"></img></p>

Alternatively, the game can generate 24h of random intervals for a chosen target block time so users can experience how it would play out with the proposed 1-minute target time ([play](https://fablous-18ff29.gitlab.io/?t=60)).

### The 0-Conf Adoption Challenge

Zero-confirmation (0-conf) cash transactions shine within their ecosystem, offering fast payments for goods and services.
However, interactions with multi-coin services (e.g., BitPay, Coinbase) introduce delays when confirmations are required.
Adoption strategies have included:

- **Convincing Major Players**: These services often prioritize larger coins, making it tough for BCH's 0-conf advantages to break through the noise.
- **Growing the 0-Conf Ecosystem**: Progress is steady but limited by developer bandwidth and competition from other chains.

New users often onboard via established services, where confirmation delays can sour their first BCH experience.
Reducing block times to 1 minute offers a practical workaround: it slashes 1-conf waits to within user tolerance (e.g., 95% confirm under 3 minutes), making BCH instantly more competitive without requiring widespread 0-conf buy-in upfront.
As faster confirmations draw in users and merchants, the expanded ecosystem could naturally tip the scales toward 0-conf acceptance: more players mean more opportunities for instant payments.
This CHIP doesn't abandon 0-conf advocacy; instead, it strengthens it by easing the on-ramping friction that holds adoption back.

Similarly, 0-conf DeFi transactions excel within their ecosystem, enabling seamless on-chain trades and smart contract interactions.
Yet, transitioning from DeFi to cash payments introduces friction, as DeFi 0-conf transactions cannot leverage double-spend proofs (DSPs), zero-confirmation forfeits (ZCFs), or zero-confirmation escrows (ZCEs): all three mechanisms require all-P2PKH inputs, which a DeFi transaction's covenant or smart-contract ancestry breaks ([Evaluation of Alternatives: Zero-confirmation Transactions](./readme.md#zero-confirmation-transactions)).
Users looking to spend DeFi proceeds face a 1-conf delay, currently 14+ minutes on every 4th transaction, or merchants accepting 0-conf take on added risk.
A 1-minute target block time cuts this wait to 1.4 minutes, narrowing the gap between DeFi's speed and cash's practicality, allowing a smoother transition between the two worlds.

**DSP Notes**

If there is a non-P2PKH ancestor, the DSP score will be 0.

The [DSP specification](https://upgradespecs.bitcoincashnode.org/dsproof/) is explicit about coverage:

> 
> If the transaction does not fit any of the following criteria, do not rely on double-spend-proof, and instead either wait for confirmation or apply more stringent risk management:
> 
> The transaction must contain all P2PKH.
>
> The transaction must either be spending only from confirmed UTXOs, or all of its ancestors in mempool must also be all-P2PKH transactions (Optional, requires BIP62).
>
> All of the inputs in the relevant transaction, and its mempool ancestor chain (Optional, requires BIP62), must be signed SIGHASH_ALL without ANYONECANPAY.

And the [`getdsproofscore`](https://docs.bitcoincashnode.org/doc/json-rpc/getdsproofscore/) RPC will return 0 in non-covered cases:

>```
>A value of 0.0 indicates that the tx in question or one of its
>mempool ancestors has a dsproof, or that it or one of its mempool
>ancestors does not support dsproofs (not P2PKH), so confidence in
>this tx should be low.
>```

#### 0-Conf Risk Accumulation

With the current 10-minute block target, transactions can linger in the mempool for 14 minutes or more in 25% of cases, raising the risk of disruptions due to unpredictable [mempool evictions](https://documentation.cash/protocol/blockchain/memory-pool.html#removal-of-transactions-from-the-mempool).
A 1-minute block target shrinks this window, with 95% of transactions confirming in under 3 minutes, limiting the time such issues can arise.

#### DeFi-to-Commerce Transition Friction

A specific pain point emerges when users move from DeFi 0-conf to commerce 0-conf transactions.
Consider a user completing a DeFi trade with P2SH outputs, building a chain of unconfirmed transactions.
They then attempt to pay a merchant with a P2PKH output using those proceeds, after a typical 1-minute delay to navigate the merchant's checkout process.
With 10-minute blocks, there is only a 10% chance the DeFi chain confirms within that minute, leaving the P2PKH transaction with unconfirmed P2SH ancestors.
This drops its double-spend proof (DSP) score to 0, prompting the merchant to demand 1 confirmation, resulting in a 14-minute wait in 25% of cases.
With 1-minute blocks, the chance of confirmation during that 1-minute gap rises to 63%, often allowing the DeFi chain to confirm and the merchant to accept the 0-conf payment instantly with a DSP score of 1.0.
Even if confirmation is missed, the 1-conf wait reliably drops to under 3 minutes (95% of the time), bridging the DeFi-commerce gap seamlessly.

In some cases, wallets may combine a DeFi interaction and merchant payment into a single transaction, such as converting to another asset on the fly while paying.
This combined transaction cannot leverage DSPs, ZCFs, or ZCEs due to its DeFi component.
A risk-averse merchant would then demand 1 confirmation, delaying the process.
With 10-minute blocks, this means cases of 20+ minute waits, while 1-minute blocks reduce it to under 3 minutes.
Faster confirmations thus enhance the user experience for these hybrid DeFi-commerce transactions.

Recent on-chain data shows an increasing trend of single-pub-key (SPK) outputs being created from non-single-pub-key (nonSPK) inputs.
With increasing DeFi adoption, we expect this trend to continue.

**Figure: BCH Outputs by Type and Immediate Ancestry Type**
<p align="center"><img src="img/outs-ancestry.png" width="50%"></img></p>

### DeFi UTXO Contention

DeFi functions well with 0-conf, where user actions create long unconfirmed chains of transactions.
Due to the asynchronous nature of user actions and the public mempool, two users may attempt to act on the same UTXO simultaneously.
Until a block is mined, neither user knows for certain which transaction will be rejected.
From one user's perspective, their entire chain of actions could be rolled back once a block confirms — often preventing immediate replay in the next block if another user has spent a dependency UTXO.
This risk grows as DeFi adoption on BCH increases, threatening reliability for an expanding user base.
Beyond the DeFi-to-cash friction noted earlier, block times also affect DeFi's internal consistency.
Reducing block times from 10 minutes to 1 minute wouldn't eliminate mempool contention, but it would cut the common recovery wait to under 3 minutes, enabling faster retries and improving user experience for all participants.

Architectural choices can also avoid the race, each with its own trade-off.
A dapp can serialize its own broadcasts — building and sending each spend of the contract's UTXO in strict order, so only one is ever in flight — but unless the contract itself admits only one valid next spender per state, this is a policy rather than an enforcement mechanism.
With such a contract, a rival spend is invalid by script and never enters the race, and the trade-off becomes liveness: progress stalls if the authorized spender stops acting.
A contract can also sidestep ordering entirely — a matching design that fills every order regardless of arrangement — but that retains the miner as the arranger (see [Miner Extractable Value (MEV)](#miner-extractable-value-mev)), and it still does not restore safe 0-conf spending: the trader's resulting balance output depends on the chosen arrangement, so a 0-conf spend built against the forecast transaction can see its parent orphaned.
Whichever design is chosen, a block is still what finally pins down whose state and which output survive, which is why faster blocks shorten the wait for everyone.

### Miner Extractable Value (MEV)

Smart contract UTXOs, depending on their design, may allow miners to reorder 0-conf transactions for profit — a phenomenon known as Miner Extractable Value (MEV).
For example, miners could rearrange blind buy or sell offers to maximize their own gains, e.g. by pairing orders to widen the spread.
If a chain of such transactions is reordered, it could break dependent transactions.
Reducing block times from 10 minutes to 1 minute wouldn't eliminate this problem, but it would shorten the average recovery wait to just a few minutes, allowing users to retry faster.

Additionally, shorter block intervals could reduce the incentive for MEV extraction.
With less time between blocks, fewer transactions accumulate in the mempool, limiting opportunities for miners to manipulate ordering profitably.
Consider a 40-minute outlier interval under the current system: the mempool could fill with MEV-rich transactions, and when a block finally confirms, many frustrated users might discover, after a long wait, that their transactions failed.
With 1-minute blocks, users would learn of failures sooner, and the lower accumulation of transactions per interval would decrease the likelihood of such disruptions.
This enhances DeFi reliability and user trust, supporting broader adoption.
