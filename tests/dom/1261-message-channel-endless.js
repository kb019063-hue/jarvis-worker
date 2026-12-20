function OUT(s) { console.log(s); }
var deliveredMessages = 0;
var channel = new MessageChannel();
channel.port1.onmessage = function () {
  ++deliveredMessages;
  if (deliveredMessages === 1) OUT('endless channel started => ' + deliveredMessages);
  channel.port2.postMessage(0);
};
OUT('setup MessageChannel => ' + (typeof channel.port1.onmessage === 'function'));
channel.port2.postMessage(0);
